#include "execution_steps/steps.hpp"

#include "storage/kept.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include <type_traits>

#include "error/error.hpp"
#include "facts.hpp"
#include "expand/common/form.hpp"
#include "expand/common/join.hpp"
#include "expand/facts/candidates.hpp"

namespace {

struct Placed {
  std::size_t at{};
  std::size_t length{};
  expand::Joined origin{};
};
static_assert(std::is_trivially_copyable_v<Placed>);

} // namespace

// NOTE: Views into the pool are taken only after the last append; the pool is never sized ahead.
expand::Candidates expand::candidates() {
  const auto spelled = [](const std::string_view stem, const std::string_view suffix) {
    const std::string_view head = stem.empty() ? suffix : stem;
    if (head.empty())
      return false;
    if (facts::letterIndex(head.front()) < 0)
      error::invalid("stem or ending '" + std::string{head} + "' outside the alphabet");
    return true;
  };

  Candidates candidates{};
  std::vector<Placed> placed{};
  internal::forEachLicensed([&](const internal::Licensed& j) {
    if (!spelled(j.stem, j.suffix))
      return;
    placed.push_back(
        {candidates.spellings.size(), j.stem.size() + j.suffix.size(), Joined{j.entry, j.inflection, j.column}});
    candidates.spellings.insert(candidates.spellings.end(), j.stem.begin(), j.stem.end());
    candidates.spellings.insert(candidates.spellings.end(), j.suffix.begin(), j.suffix.end());
  });

  const std::string_view pool{candidates.spellings.data(), candidates.spellings.size()};
  candidates.forms.reserve(placed.size());
  for (const Placed& p : placed)
    candidates.forms.push_back(Form{pool.substr(p.at, p.length), p.origin});
  return candidates;
}

void execution_steps::candidates::makeCandidates() {
  using expand::candidates;
  using storage::kept;
  kept.candidates = candidates();
}
