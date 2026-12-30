#include "user_storage.hpp"

#include <sager.hpp>

#include <cstddef>

namespace Site {
namespace {

// INFO: What a reader does changes one sentence at a time, so more than this at once is a mistake of ours.
constexpr std::size_t kMostSentencesLosingWork = 2;

bool isSafe(const std::string_view stored, const std::string_view next) {
  std::size_t losingWork = 0;
  auto before = Sager::sentenceAfter(stored, 0);
  auto after = Sager::sentenceAfter(next, 0);
  while (before && after) {
    if (Sager::lineOf(stored, *before) != Sager::lineOf(next, *after))
      return false;
    if (Sager::workUnder(next, *after).size() < Sager::workUnder(stored, *before).size())
      ++losingWork;

    before = Sager::sentenceAfter(stored, *before);
    after = Sager::sentenceAfter(next, *after);
  }

  const bool hasAllSentences = !before && !after;
  return hasAllSentences && losingWork <= kMostSentencesLosingWork;
}

} // namespace

std::string_view UserStorage::book(const std::uint32_t at) const {
  return at < books.size() ? std::string_view{books[at]} : std::string_view{};
}

bool UserStorage::keepBook(const std::uint32_t at, const std::string_view next) {
  const auto stored = book(at);
  if (stored == next)
    return true;

  const bool isNew = stored.empty();
  if (!isNew && !isSafe(stored, next))
    return false;

  if (at >= books.size())
    books.resize(std::size_t{at} + 1);
  books[at] = next;
  return true;
}

void UserStorage::removeBook(const std::uint32_t at) {
  if (at < books.size())
    books[at] = {};
}

} // namespace Site
