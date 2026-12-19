#include "execution_steps/steps.hpp"

#include "emitter/relationship_emitter/addon_header.hpp"
#include "error/error.hpp"
#include "helpers/check.hpp"
#include "helpers/trie.hpp"
#include "storage/image.hpp"
#include "storage/image_destination.hpp"
#include "util/cpp_source.hpp"
#include "util/file_write.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace emitter {
namespace {

void writeAffixTries(std::string& out, const ImageData& image) {
  const auto writeTrie = [&](const std::string_view name, const std::map<std::string, rel::Run>& runs) {
    const auto nodes = helpers::trie(runs);
    for (const auto& node : nodes)
      helpers::check((node.mask & facts::kFoldedAwayMask) == 0, "an affix node only uses folded letters");
    util::cpp::array(out, name, nodes);
  };

  std::map<std::string, rel::Run> endings{};
  for (unsigned i = 0; i < image.endings.size(); ++i) {
    const std::string_view text{image.strings.blob().data() + image.endings[i].text};
    endings.emplace(std::string(text.rbegin(), text.rend()), rel::Run{i, 1});
  }
  writeTrie("kAffixBackNodes", endings);

  std::vector<std::uint16_t> ids{};
  for (const auto kind : {latin::AddonKind::prefix, latin::AddonKind::suffix}) {
    std::map<std::string, std::vector<std::uint16_t>> byText{};
    for (const auto& a : image.addons) {
      if (a.kind != kind || a.fixLength == 0)
        continue;
      std::string text(image.addonText.blob().data() + a.fix, a.fixLength);
      if (kind == latin::AddonKind::suffix)
        std::ranges::reverse(text);
      byText[text].push_back(a.id);
    }
    std::map<std::string, rel::Run> runs{};
    for (const auto& [text, matches] : byText) {
      runs.emplace(text, rel::Run{static_cast<unsigned>(ids.size()), static_cast<unsigned>(matches.size())});
      ids.insert(ids.end(), matches.begin(), matches.end());
    }
    writeTrie(kind == latin::AddonKind::prefix ? "kPrefixNodes" : "kSuffixNodes", runs);
  }
  util::cpp::array(out, "kIds", ids);
}

void writeKinds(std::string& out, const ImageData& image) {
  std::array<rel::Run, std::to_underlying(latin::AddonKind::packon) + 1> runs{};
  std::array<std::uint64_t, std::numeric_limits<unsigned char>::max() + 1> tackons{};
  for (const auto& a : image.addons) {
    auto& run = runs[std::to_underlying(a.kind)];
    if (rel::empty(run))
      run.first = a.id;
    if (a.kind == latin::AddonKind::tackon) {
      helpers::check(run.count < std::numeric_limits<std::uint64_t>::digits, "the tackon mask fits in one word");
      if (a.fixLength != 0) {
        const auto last = static_cast<unsigned char>(image.addonText.blob()[a.fix + a.fixLength - 1]);
        tackons[last] |= std::uint64_t{1} << run.count;
      }
    }
    ++run.count;
  }
  util::cpp::array(out, "kKinds", runs);
  util::cpp::array(out, "kTackonsEndingIn", tackons);
}

} // namespace

std::string addonHeader(const ImageData& image) {
  std::string out{"// INFO: Written by gen from ADDONS.LAT and the ordered inflections. The accessors are in "
                  "src/search/addons.hpp.\n#pragma once\n\n#include \"search/relationship_schema.hpp\"\n\n"
                  "#include <array>\n#include <cstdint>\n#include <type_traits>\n\nnamespace whitaker::addons {\n\n"};
  util::cpp::definition<Addon>(out);
  util::cpp::textPool(out, "kAddonText", image.addonText.blob());
  util::cpp::array(out, "kAddons", image.addons);
  writeKinds(out, image);
  writeAffixTries(out, image);
  out += "} // namespace whitaker::addons\n";
  return out;
}

} // namespace emitter

void execution_steps::image_file::writeAddonHeader() {
  const auto path = storage::destination.parent_path().parent_path() / "generated" / "addons.h";
  if (!util::fileWrite(path, emitter::addonHeader(storage::image)))
    error::fatal("image: cannot write the add-on header");
}
