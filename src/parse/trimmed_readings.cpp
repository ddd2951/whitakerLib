#include "parse/find_readings.hpp"

#include "facts.hpp"
#include "latin.hpp"
#include "parse/word_readings.hpp"
#include "search/affix_walks.hpp"
#include "search/relationship_image.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace whitaker::parse {
namespace {

// INFO: Trim's test with a common reading always left, so it asks only whether an ending is one WORDS leaves out.
inline constexpr facts::RarityEvidence kLeftOut{
    .someNotArchaic = true, .someNotMedieval = true, .someNotUncommon = true};

[[nodiscard]] bool alreadyRead(const Work& out, const Match& reading) {
  for (int i = 0; i < out.count; ++i)
    if (out.matches[i].entry == reading.entry && grammar(out.matches[i]) == grammar(reading))
      return true;
  return false;
}

void addRowReadings(Work& out, const std::string_view word, const std::string_view stem, const rel::StemEntry& entry,
                    const rel::Run endings) {
  for (const rel::ClassRowRecord& row : rel::rowsWithEnding(entry.rows, endings)) {
    const rel::InflectionRecord inflection = rel::inflection(row.inflect);
    if (!kLeftOut.drops(inflection.age, inflection.frequency) ||
        !latin::stemKeyAdmits(entry.stemKey, inflection.stemKey, entry.part) ||
        !latin::allowedStem(latin::AllowSet{inflection.allow}, entry.verbKind,
                            (entry.rules & rel::kRuleConjThreeOne) != 0, stem))
      continue;
    const rel::Result found =
        rel::resultOf({.dictionary = entry.dictionary, .stem = entry.column, .description = row.description});
    Match reading{};
    fillFromImage(out, reading, word, found);
    if (alreadyRead(out, reading))
      continue;
    Match* const added = newMatch(out);
    if (!added)
      return;
    *added = reading;
  }
}

void addStemReadings(Work& out, const std::string_view word) {
  const auto folded = facts::foldedLetters(word);
  const std::string_view text{folded.data(), word.size()};
  std::array<std::uint32_t, facts::kMaxWordCharacters + 1> stemAt{};
  const std::uint32_t stemCuts = two_ended::walkFrontHeadMarks(text, stemAt);
  affix_walks::Marks::walk<true>(addons::kAffixBack, text, [&](const unsigned cut, const rel::Run run) {
    if (!cut || !(stemCuts & (std::uint32_t{1} << cut)))
      return;
    const rel::Run endings = rel::inflections(affix_walks::kEndings[run.first]);
    const rel::Run stems = two_ended::frontRun(stemAt[cut]);
    for (std::uint32_t s = stems.first; s < rel::end(stems); ++s) {
      const rel::StemEntry entry = rel::stemEntry(s);
      if (entry.stemKey != rel::kPlainPassOnly)
        addRowReadings(out, word, word.substr(0, cut), entry, endings);
    }
  });
}

} // namespace

// NOTE: This only returns readings that would have been trimmed. Run it after a normal analyze, not alone. Our own
//  tests showed this was very rare, and when it was needed it was mostly for poetry.
void addTrimmedReadings(Work& out, const std::string_view word) {
  const int kept = out.count;
  addStemReadings(out, word);
  // NOTE: As addEncliticReadings: the trim that flagged virumque was its base's.
  if (out.count == kept)
    for (const addons::Addon& tackon : addons::addonsOf(latin::AddonKind::tackon).first(kEncliticTackons)) {
      const std::string_view base = withoutTackon(word, tackon);
      if (base.empty())
        continue;
      const int before = out.count;
      addStemReadings(out, base);
      if (out.count != before) {
        prependAddon(out, before, tackon);
        break;
      }
    }
  keepOnly(out, 0, [kept](const int i) { return i >= kept; });
}

} // namespace whitaker::parse
