#include "execution_steps/steps.hpp"

#include "error/error.hpp"
#include "helpers/by_part.hpp"
#include "helpers/field.hpp"
#include "helpers/fields.hpp"
#include "helpers/labels_follow.hpp"
#include "helpers/letter.hpp"
#include "helpers/letters.hpp"
#include "helpers/parsed.hpp"
#include "helpers/part.hpp"
#include "helpers/printable.hpp"
#include "helpers/split.hpp"
#include "helpers/trimmed.hpp"
#include "helpers/where.hpp"
#include "source/schemes.hpp"
#include "storage/entries.hpp"
#include "util/reflect_util.hpp"
#include "word/entries.hpp"

#include <cstddef>
#include <meta>
#include <string>
#include <string_view>
#include <variant>

namespace {

namespace scheme = source::scheme::uniques;
using helpers::byPart;
using helpers::field;
using helpers::Fields;
using helpers::labelsFollow;
using helpers::letter;
using helpers::letters;
using helpers::Parsed;
using helpers::part;
using helpers::printable;
using helpers::split;
using helpers::trimmed;
using helpers::where;
using word::UniquesEntry;

namespace unique {

using Line = Fields<scheme::kMaxFields>;

consteval std::meta::info memberNamed(const std::meta::info type, const std::string_view id) {
  for (const std::meta::info member :
       std::meta::nonstatic_data_members_of(type, std::meta::access_context::unchecked()))
    if (std::meta::identifier_of(member) == id)
      return member;
  return {};
}

consteval std::meta::info entryFor(const std::meta::info inflection) {
  for (const std::meta::info alternative : std::meta::template_arguments_of(std::meta::dealias(^^latin::Entry)))
    if (util::onlyTag<latin::Part>(alternative) == util::onlyTag<latin::Part>(inflection))
      return alternative;
  return {};
}

// NOTE: After the inflection, UNIQUES gives the entry's own members, in order.
template <typename I>
Parsed<latin::Entry> entryOf(const I& inflection, const Line& f, const std::size_t at, const std::string_view where) {
  constexpr std::meta::info entry = entryFor(^^I);
  if constexpr (entry == std::meta::info{}) {
    error::invalid("part " + std::string{util::enumToSv(latin::partTag<I>())}, where);
  } else {
    using E = [:entry:];
    E out{};
    std::size_t i = at;
    template for (constexpr auto to : util::kMembers<E>) {
      using M = [:std::meta::type_of(to):];
      constexpr std::string_view id = std::meta::identifier_of(to);
      if constexpr (constexpr auto from = memberNamed(^^I, id); from != std::meta::info{}) {
        out.[:to:] = inflection.[:from:];
      } else {
        if (i >= f.count)
          error::invalid("record ending before its " + std::string{id}, where);
        out.[:to:] = field<M>(f, i++, where);
      }
    }
    return {out, i - at};
  }
}

std::string_view form(const std::string_view raw, const std::string_view where) {
  const std::string_view text = trimmed(raw, scheme::kTrailingPadding);
  if (text.empty())
    error::invalid("blank word line", where);
  letters(text, "word", where);
  return text;
}

consteval std::size_t lineOf(const std::meta::info member) { return util::onlyTag<word::OnLine>(member).line; }

word::Labels labels(const Line& f, std::size_t at, const std::string_view where) {
  labelsFollow(f, at, util::kMembers<word::Labels>.size(), "grammar", where);
  word::Labels out{};
  template for (constexpr auto member : util::kMembers<word::Labels>) {
    using M = [:std::meta::type_of(member):];
    out.[:member:] = letter<M>(f.at[at++], std::meta::identifier_of(member), where);
  }
  return out;
}

UniquesEntry parse(const source::Lines<word::UniquesEntry>& lines, const std::string_view where) {
  const Line f = split<Line>(lines[lineOf(^^UniquesEntry::inflection)], scheme::kWhitespace, where);
  if (f.count == 0)
    error::invalid("attribute line without fields", where);
  std::size_t at = 1;
  const auto inflection = byPart<latin::Inflection>(part(scheme::kParts, "UNIQUES", f.at[0], where), f, at, where);
  at += inflection.fields;
  const auto grammar = std::visit([&](const auto& value) { return entryOf(value, f, at, where); }, inflection.value);
  at += grammar.fields;
  return {
      .form = form(lines[lineOf(^^UniquesEntry::form)], where),
      .inflection = inflection.value,
      .grammar = grammar.value,
      .labels = labels(f, at, where),
      .senses = printable(lines[lineOf(^^UniquesEntry::senses)], "meaning", where),
  };
}

} // namespace unique

} // namespace

void execution_steps::uniques::parseUniquesRecords() {
  auto& uniques = storage::entries<word::UniquesEntry>;
  uniques.resize(source::count<word::UniquesEntry>());
  for (word::UniquesRow entry{}; entry.value < uniques.size(); ++entry.value)
    uniques[entry.value] = unique::parse(source::lines(entry), where(entry));
}
