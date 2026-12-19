#include "execution_steps/steps.hpp"

#include "error/error.hpp"
#include "storage/encoded_meanings.hpp"
#include "storage/image.hpp"

#include <whitaker.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <functional>
#include <inplace_vector>
#include <limits>
#include <numeric>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

using namespace emitter;

constexpr std::size_t kLiterals = 48;
constexpr std::size_t kLongestSymbol = 8;
constexpr std::size_t kLongestObject = rel::kMeaningCopyBytes;
constexpr std::size_t kMaxPages = 29;
constexpr std::size_t kObjects = kMaxPages * (255 - kMaxPages);
// NOTE: State 31 is reserved for the decoder's empty cache marker.
static_assert(1 + kMaxPages + 1 <= (1u << rel::kMeaningStateBits) - 1,
              "tier 1, every page and the escape page each need a start state");
static_assert(kLiterals <= 255 - kMaxPages, "every literal fits below the first opener");
static_assert(256 - kLiterals <= 255 - kMaxPages, "every rare character fits the escape page");
constexpr std::size_t kRounds = 12;
constexpr std::int64_t kEntryBytes = rel::kMeaningEntryBytes;

using Counts = std::unordered_map<std::string_view, std::int64_t>;

struct TextHash {
  using is_transparent = void;
  std::size_t operator()(const std::string_view text) const { return std::hash<std::string_view>{}(text); }
};

template <typename T> using TextMap = std::unordered_map<std::string, T, TextHash, std::equal_to<>>;

[[nodiscard]] bool longerFirst(const std::string_view x, const std::string_view y) {
  return x.size() != y.size() ? x.size() > y.size() : x < y;
}

template <typename T, typename Order = std::ranges::less>
[[nodiscard]] std::vector<T> sortedDistinct(std::vector<T> items, const Order order = {}) {
  std::ranges::sort(items, order);
  const auto [first, last] = std::ranges::unique(items);
  items.erase(first, last);
  return items;
}

[[nodiscard]] std::string_view textAt(const StringSection& strings, const std::uint32_t offset) {
  const std::string_view text = std::string_view{strings.blob()}.substr(offset);
  return text.substr(0, text.find('\0'));
}

[[nodiscard]] std::string_view withoutTrailingSemicolon(const std::string_view meaning) {
  return meaning.ends_with(';') ? meaning.substr(0, meaning.size() - 1) : meaning;
}

// NOTE: Stable training order keeps the image reproducible.
[[nodiscard]] std::vector<std::string_view> distinctMeanings(const ImageData& image) {
  std::vector<std::string_view> texts{};
  texts.reserve(image.dictionaries.size());
  for (const auto& dictionary : image.dictionaries) {
    const std::string_view meaning = textAt(image.meanings, dictionary.meaning);
    if (meaning.size() > whitaker::kMaxMeaningLength)
      error::fatal(std::format("a meaning has {} characters, more than kMaxMeaningLength: {}", meaning.size(), meaning));
    texts.push_back(withoutTrailingSemicolon(meaning));
  }
  return sortedDistinct(std::move(texts));
}

struct Alphabet {
  std::inplace_vector<unsigned char, 256> byFrequency{};
  std::array<std::uint32_t, 256> rank{};
  std::array<std::int64_t, 256> cost{};
};

[[nodiscard]] Alphabet alphabet(const std::vector<std::string_view>& texts) {
  std::array<std::int64_t, 256> counts{};
  for (const std::string_view text : texts)
    for (const char c : text)
      ++counts[static_cast<unsigned char>(c)];
  Alphabet a{};
  for (std::size_t c = 0; c < counts.size(); ++c)
    if (counts[c] != 0)
      a.byFrequency.push_back(static_cast<unsigned char>(c));
  std::ranges::stable_sort(a.byFrequency, std::ranges::greater{}, [&](const unsigned char c) { return counts[c]; });
  a.rank.fill(static_cast<std::uint32_t>(a.byFrequency.size()));
  for (std::size_t i = 0; i < a.byFrequency.size(); ++i) {
    a.rank[a.byFrequency[i]] = static_cast<std::uint32_t>(i);
    a.cost[a.byFrequency[i]] = i < kLiterals ? 1 : 2;
  }
  return a;
}

struct Trie {
  std::size_t width{};
  std::vector<std::uint32_t> children{};
  std::vector<bool> terminal{};
};

[[nodiscard]] Trie trie(const Alphabet& a, const std::vector<std::string>& words) {
  Trie t{.width = a.byFrequency.size(),
         .children = std::vector<std::uint32_t>(a.byFrequency.size()),
         .terminal = {false}};
  for (const std::string& word : words) {
    std::uint32_t node = 0;
    for (const char c : word) {
      const auto rank = a.rank[static_cast<unsigned char>(c)];
      assert(rank < t.width);
      const std::size_t at = node * t.width + rank;
      if (t.children[at] == 0) {
        t.children[at] = static_cast<std::uint32_t>(t.terminal.size());
        t.terminal.push_back(false);
        t.children.resize(t.children.size() + t.width);
      }
      node = t.children[at];
    }
    t.terminal[node] = true;
  }
  return t;
}

template <typename Found>
void forEachMatchEnd(const Trie& t, const Alphabet& a, const std::string_view text, const std::size_t from,
                     const std::size_t stop, const Found& found) {
  std::uint32_t node = 0;
  for (std::size_t j = from; j < stop; ++j) {
    const auto rank = a.rank[static_cast<unsigned char>(text[j])];
    assert(rank < t.width);
    node = t.children[node * t.width + rank];
    if (node == 0)
      return;
    if (t.terminal[node])
      found(j + 1);
  }
}

struct TrainedVocabulary {
  std::vector<std::string> symbols{}, objects{};
  std::size_t pages{};
};

struct ParseTries {
  Trie symbols{}, objects{};
};

[[nodiscard]] std::vector<std::string> withLiterals(const Alphabet& a, std::vector<std::string> symbols) {
  for (const unsigned char c : a.byFrequency | std::views::take(kLiterals))
    symbols.emplace_back(1, static_cast<char>(c));
  return symbols;
}

[[nodiscard]] ParseTries makeParseTries(const Alphabet& a, const std::vector<std::string>& symbols,
                                       const std::vector<std::string>& objects) {
  return {.symbols = trie(a, withLiterals(a, symbols)), .objects = trie(a, objects)};
}

enum class PartKind : std::uint8_t {
  symbol,
  object,
  escape,
};

struct Part {
  PartKind kind{};
  std::uint32_t begin{};
  std::uint32_t length{};
};

struct Parse {
  std::int64_t bytes{};
  std::vector<Part> parts{};
};

// NOTE: The start state can supply the first page opener. Slice boundaries arrive in ascending order.
[[nodiscard]] Parse parse(const std::string_view text, const ParseTries& tries, const Alphabet& a,
                          const bool startState, const std::span<const std::size_t> breaks = {}) {
  const std::size_t n = text.size();
  assert(breaks.empty() || breaks.back() <= n);
  std::vector<std::int64_t> best(n + 1, 0);
  std::vector<Part> choice(n + 1);
  auto nextBreak = breaks.rbegin();
  std::size_t limit = n;
  for (std::size_t i = n; i-- > 0;) {
    while (nextBreak != breaks.rend() && *nextBreak > i) {
      limit = *nextBreak;
      ++nextBreak;
    }
    const std::int64_t opened = startState && i == 0 ? 1 : 2;
    std::int64_t fewest = std::numeric_limits<std::int64_t>::max();
    Part chosen{};
    const auto take = [&](const PartKind kind, const std::int64_t bytes, const std::size_t end) {
      if (bytes + best[end] < fewest) {
        fewest = bytes + best[end];
        chosen = {.kind = kind, .begin = static_cast<std::uint32_t>(i), .length = static_cast<std::uint32_t>(end - i)};
      }
    };
    forEachMatchEnd(tries.symbols, a, text, i, limit,
                    [&](const std::size_t end) { take(PartKind::symbol, 1, end); });
    forEachMatchEnd(tries.objects, a, text, i, limit,
                    [&](const std::size_t end) { take(PartKind::object, opened, end); });
    if (a.cost[static_cast<unsigned char>(text[i])] == 2)
      take(PartKind::escape, opened, i + 1);
    best[i] = fewest;
    choice[i] = chosen;
  }
  Parse p{.bytes = best[0]};
  for (std::size_t i = 0; i < n; i += choice[i].length)
    p.parts.push_back(choice[i]);
  return p;
}

[[nodiscard]] bool isLetter(const char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }

[[nodiscard]] bool isSeparator(const char c) { return c == ';' || c == ','; }

// NOTE: Whole words and senses let training find long objects in its first round.
[[nodiscard]] Counts seeds(const std::vector<std::string_view>& texts) {
  Counts counts{};
  const auto count = [&](const std::string_view text, const std::size_t start, const std::size_t end) {
    const std::size_t length = end - start;
    if (length >= 3 && length <= kLongestObject)
      ++counts[text.substr(start, length)];
  };
  for (const std::string_view text : texts) {
    std::size_t previousSeedEnd = 0;
    for (std::size_t end = 0; end < text.size();) {
      if (!isLetter(text[end])) {
        ++end;
        continue;
      }
      const std::size_t start = end++;
      while (end < text.size() && isLetter(text[end]))
        ++end;
      std::size_t after = end;
      while (after < text.size() && after - end < 2 && !isLetter(text[after]))
        ++after;
      count(text, start, after);

      const std::size_t before = start > previousSeedEnd ? start - 1 : start;
      previousSeedEnd = end < text.size() && text[end] == ' ' ? end + 1 : end;
      count(text, before, previousSeedEnd);
    }

    for (std::size_t end = 0; end < text.size();) {
      if (isSeparator(text[end])) {
        ++end;
        continue;
      }
      const std::size_t start = end++;
      while (end < text.size() && !isSeparator(text[end]))
        ++end;
      if (end < text.size())
        ++end;
      if (end < text.size() && text[end] == ' ')
        ++end;
      count(text, start, end);
    }
  }
  return counts;
}

[[nodiscard]] std::vector<std::string> topCandidates(const Counts& gains, const std::size_t keep) {
  std::vector<std::pair<std::int64_t, std::string_view>> order{};
  for (const auto& [text, gain] : gains)
    if (gain > 0)
      order.emplace_back(-gain, text);
  const std::size_t count = std::min(keep, order.size());
  std::ranges::partial_sort(order, order.begin() + static_cast<std::ptrdiff_t>(count));
  std::vector<std::string> kept{};
  kept.reserve(count);
  for (const auto& [gain, text] : order | std::views::take(count))
    kept.emplace_back(text);
  return kept;
}

[[nodiscard]] std::size_t pagesFor(const std::size_t objects, const std::size_t slotsPerPage) {
  return (objects + slotsPerPage - 1) / slotsPerPage;
}

[[nodiscard]] std::optional<std::vector<std::string>> chooseSymbols(const Counts& gains, const std::size_t pages,
                                                                    const std::size_t objects) {
  const std::size_t firstOpener = 255 - pages;
  if (pagesFor(objects, firstOpener) > pages)
    return std::nullopt;
  return topCandidates(gains, firstOpener - kLiterals);
}

[[nodiscard]] std::vector<std::string> chooseObjects(const Counts& candidates, const std::vector<std::string>& symbols,
                                                     const Alphabet& a) {
  constexpr std::int64_t objectCodeBytes = 2;
  const ParseTries symbolsOnly = makeParseTries(a, symbols, {});
  const std::unordered_set<std::string_view> isSymbol(symbols.begin(), symbols.end());
  Counts gains{};
  for (const auto& [text, count] : candidates) {
    if (text.size() < 2 || isSymbol.contains(text))
      continue;
    if (const std::int64_t bytes = parse(text, symbolsOnly, a, false).bytes; bytes > objectCodeBytes)
      gains[text] = count * (bytes - objectCodeBytes) - (static_cast<std::int64_t>(text.size()) + kEntryBytes);
  }
  return topCandidates(gains, kObjects);
}

[[nodiscard]] TrainedVocabulary trainVocabulary(const std::vector<std::string_view>& texts, const Alphabet& a) {
  const Counts seeded = seeds(texts);
  TrainedVocabulary t{.pages = pagesFor(kObjects, 255)};
  ParseTries current = makeParseTries(a, {}, {});
  for (std::size_t round = 0; round < kRounds; ++round) {
    Counts candidates{};
    for (const std::string_view text : texts) {
      const std::vector<Part> parts = parse(text, current, a, true).parts;
      for (std::size_t i = 0; i < parts.size(); ++i) {
        ++candidates[text.substr(parts[i].begin, parts[i].length)];
        if (i + 1 < parts.size() && parts[i].length + parts[i + 1].length <= kLongestObject)
          ++candidates[text.substr(parts[i].begin, parts[i].length + parts[i + 1].length)];
      }
    }
    Counts symbolGains{};
    for (const auto& [text, count] : candidates) {
      if (text.size() < 2 || text.size() > kLongestSymbol)
        continue;
      std::int64_t literalBytes = 0;
      for (const char c : text)
        literalBytes += a.cost[static_cast<unsigned char>(c)];
      symbolGains[text] = count * (literalBytes - 1) - (static_cast<std::int64_t>(text.size()) + kEntryBytes);
    }
    const auto chooseFitting = [&] {
      std::optional<std::vector<std::string>> chosen{};
      while (!(chosen = chooseSymbols(symbolGains, t.pages, t.objects.size()))) {
        ++t.pages;
        assert(t.pages <= kMaxPages);
      }
      t.symbols = std::move(*chosen);
    };
    chooseFitting();
    if (round == 0) {
      Counts offered = candidates;
      for (const auto& [text, count] : seeded)
        offered[text] += count;
      t.objects = chooseObjects(offered, t.symbols, a);
    } else {
      t.objects = chooseObjects(candidates, t.symbols, a);
    }
    if (pagesFor(t.objects.size(), 255 - t.pages) > t.pages)
      chooseFitting();
    current = makeParseTries(a, t.symbols, t.objects);
  }
  // TODO: Prune the tables to save about 2 KB.
  return t;
}

struct Layout {
  std::size_t firstOpener{};
  TextMap<std::uint8_t> symbolValue{};
  TextMap<std::pair<std::uint8_t, std::uint8_t>> objectPlace{};
  std::array<std::uint8_t, 256> escapeSlot{};
  std::vector<std::string> entryTexts{};
  std::array<std::uint32_t, 256> base{};
  std::vector<std::uint8_t> startBytes{};
};

[[nodiscard]] Layout layOut(const Alphabet& a, const TrainedVocabulary& t) {
  // NOTE: Slots use byte values with base zero, so the byte after a slot indexes the entry table directly.
  Layout l{.firstOpener = 255 - t.pages};
  const std::size_t escapeBase = 256 + t.pages * l.firstOpener;
  const std::size_t literals = std::min(kLiterals, a.byFrequency.size());
  l.entryTexts.resize(escapeBase + a.byFrequency.size() - literals);
  const std::vector<std::string> symbols = sortedDistinct(withLiterals(a, t.symbols), longerFirst);
  l.symbolValue.reserve(symbols.size());
  for (std::size_t i = 0; i < symbols.size(); ++i) {
    l.symbolValue[symbols[i]] = static_cast<std::uint8_t>(i);
    l.entryTexts[i] = symbols[i];
  }
  const std::vector<std::string> objects = sortedDistinct(t.objects, longerFirst);
  l.objectPlace.reserve(objects.size());
  for (std::size_t i = 0; i < objects.size(); ++i) {
    const std::size_t page = i / l.firstOpener, slot = i % l.firstOpener;
    l.objectPlace[objects[i]] = {static_cast<std::uint8_t>(l.firstOpener + page), static_cast<std::uint8_t>(slot)};
    l.entryTexts[256 + page * l.firstOpener + slot] = objects[i];
  }
  for (std::size_t i = literals; i < a.byFrequency.size(); ++i) {
    l.escapeSlot[a.byFrequency[i]] = static_cast<std::uint8_t>(i - literals);
    l.entryTexts[escapeBase + i - literals] = std::string(1, static_cast<char>(a.byFrequency[i]));
  }
  for (std::size_t v = l.firstOpener; v < 255; ++v)
    l.base[v] = static_cast<std::uint32_t>(256 + (v - l.firstOpener) * l.firstOpener);
  l.base[255] = static_cast<std::uint32_t>(escapeBase);
  l.startBytes.push_back(0);
  for (std::size_t page = 0; page < t.pages; ++page)
    l.startBytes.push_back(static_cast<std::uint8_t>(l.firstOpener + page));
  l.startBytes.push_back(255);
  return l;
}

struct Text {
  std::string text{};
  std::vector<std::uint32_t> entries{};
};

[[nodiscard]] std::string superstring(const std::vector<std::string>& entryTexts) {
  const std::vector<std::string> words = sortedDistinct(entryTexts, longerFirst);
  std::vector<std::string_view> kept{};
  std::unordered_set<std::string_view> inside{};
  for (const std::string& word : words) {
    if (word.empty() || inside.contains(word))
      continue;
    kept.push_back(word);
    for (std::size_t from = 0; from < word.size(); ++from)
      for (std::size_t to = from + 1; to <= word.size(); ++to)
        inside.insert(std::string_view{word}.substr(from, to - from));
  }
  constexpr std::size_t kNone = std::numeric_limits<std::size_t>::max();
  std::vector<std::size_t> successor(kept.size(), kNone), prefixOverlap(kept.size()), group(kept.size());
  std::vector<bool> hasLeft(kept.size());
  std::ranges::iota(group, 0uz);
  const auto root = [&](std::size_t i) {
    while (group[i] != i)
      i = group[i] = group[group[i]];
    return i;
  };
  // NOTE: Each match joins the tail of one chain to the head of another.
  for (std::size_t n = kLongestObject - 1; n > 0; --n) {
    std::unordered_map<std::string_view, std::vector<std::size_t>> byPrefix{};
    for (std::size_t i = 0; i < kept.size(); ++i)
      if (kept[i].size() > n && !hasLeft[i])
        byPrefix[kept[i].substr(0, n)].push_back(i);
    for (std::size_t i = 0; i < kept.size(); ++i) {
      if (kept[i].size() <= n || successor[i] != kNone)
        continue;
      const auto next = byPrefix.find(kept[i].substr(kept[i].size() - n));
      if (next == byPrefix.end())
        continue;
      auto& candidates = next->second;
      for (std::size_t c = 0; c < candidates.size(); ++c) {
        const std::size_t v = candidates[c];
        if (hasLeft[v] || root(v) == root(i))
          continue;
        successor[i] = v;
        prefixOverlap[v] = n;
        hasLeft[v] = true;
        group[root(v)] = root(i);
        candidates.erase(candidates.begin() + static_cast<std::ptrdiff_t>(c));
        break;
      }
    }
  }
  std::string text{};
  for (std::size_t i = 0; i < kept.size(); ++i) {
    if (hasLeft[i])
      continue;
    text += kept[i];
    for (std::size_t v = successor[i]; v != kNone; v = successor[v])
      text += kept[v].substr(prefixOverlap[v]);
  }
  return text;
}

[[nodiscard]] Text packEntryText(const std::vector<std::string>& entryTexts) {
  Text t{.text = superstring(entryTexts)};
  t.entries.reserve(entryTexts.size());
  for (const std::string& piece : entryTexts) {
    const std::size_t at = piece.empty() ? 0 : t.text.find(piece);
    assert(at != std::string::npos);
    assert(at < std::size_t{1} << (32 - rel::kMeaningPieceBits) && piece.size() <= kLongestObject);
    t.entries.push_back(static_cast<std::uint32_t>(at << rel::kMeaningPieceBits | piece.size()));
  }
  // NOTE: Padding lets the decoder copy a full block near the end of the pool.
  t.text.append(rel::kMeaningCopyBytes, '\0');
  return t;
}

struct Inside {
  std::string_view host{};
  std::size_t at{};
};

struct Containment {
  std::vector<std::string_view> hosts{};
  std::unordered_map<std::string_view, Inside> inside{};
  std::unordered_map<std::string_view, std::vector<std::size_t>> breaks{};
};

constexpr std::size_t kWindowBytes = sizeof(std::uint64_t);

using ByteWindowIndex = std::unordered_map<std::uint64_t, std::vector<std::uint32_t>>;

[[nodiscard]] std::uint64_t byteWindow(const std::string_view text, const std::size_t at) {
  std::uint64_t window{};
  std::memcpy(&window, text.data() + at, kWindowBytes);
  return window;
}

[[nodiscard]] ByteWindowIndex indexByteWindows(const std::string& joined) {
  ByteWindowIndex index{};
  for (std::size_t at = 0; at + kWindowBytes <= joined.size(); ++at)
    index[byteWindow(joined, at)].push_back(static_cast<std::uint32_t>(at));
  return index;
}

[[nodiscard]] std::size_t firstMeaningOccurrence(const std::string& joined, const ByteWindowIndex& index,
                                                 const std::string_view text, const std::size_t excludedOffset) {
  if (text.size() < kWindowBytes) {
    const std::boyer_moore_horspool_searcher searcher(text.begin(), text.end());
    for (auto from = joined.begin();;) {
      const auto at = std::search(from, joined.end(), searcher);
      if (at == joined.end())
        return std::string::npos;
      const auto offset = static_cast<std::size_t>(at - joined.begin());
      if (offset != excludedOffset)
        return offset;
      from = at + 1;
    }
  }
  const auto starts = index.find(byteWindow(text, 0));
  if (starts == index.end())
    return std::string::npos;
  for (const std::size_t at : starts->second)
    if (at != excludedOffset && std::string_view{joined}.substr(at, text.size()) == text)
      return at;
  return std::string::npos;
}

// NOTE: Meanings contain no NUL bytes, so the separators rule out matches across meanings.
[[nodiscard]] Containment containment(const std::vector<std::string_view>& texts) {
  Containment c{};
  std::string joined{};
  std::vector<std::size_t> starts{};
  std::vector<std::string_view> contained{};
  {
    const std::vector<std::string_view> order = sortedDistinct(texts, longerFirst);
    std::string all{};
    std::vector<std::size_t> self{};
    for (const std::string_view text : order) {
      self.push_back(all.size());
      all.append(text).push_back('\0');
    }
    const ByteWindowIndex allIndex = indexByteWindows(all);
    for (std::size_t i = 0; i < order.size(); ++i) {
      if (!order[i].empty() && firstMeaningOccurrence(all, allIndex, order[i], self[i]) != std::string::npos) {
        contained.push_back(order[i]);
        continue;
      }
      c.hosts.push_back(order[i]);
      starts.push_back(joined.size());
      joined.append(order[i]).push_back('\0');
    }
  }

  const ByteWindowIndex hostIndex = indexByteWindows(joined);
  for (const std::string_view text : contained) {
    const std::size_t found = firstMeaningOccurrence(joined, hostIndex, text, std::string::npos);
    assert(found != std::string::npos);
    const std::size_t host = static_cast<std::size_t>(std::ranges::upper_bound(starts, found) - starts.begin()) - 1;
    const Inside in{.host = c.hosts[host], .at = found - starts[host]};
    c.inside[text] = in;
    c.breaks[in.host].push_back(in.at);
    c.breaks[in.host].push_back(in.at + text.size());
  }
  for (auto& [host, at] : c.breaks)
    at = sortedDistinct(std::move(at));
  return c;
}

[[nodiscard]] std::size_t fullCodeBytes(const Part part) {
  switch (part.kind) {
    case PartKind::symbol:
      return 1;
    case PartKind::object:
    case PartKind::escape:
      return 2;
  }
  std::unreachable();
}

[[nodiscard]] std::vector<std::uint8_t> encodedBytes(const std::string_view text, const std::vector<Part>& parts,
                                                     const Layout& l) {
  std::vector<std::uint8_t> out{};
  out.reserve(2 * parts.size());
  for (const Part part : parts) {
    const std::string_view piece = text.substr(part.begin, part.length);
    switch (part.kind) {
      case PartKind::symbol:
        out.push_back(l.symbolValue.at(piece));
        break;
      case PartKind::object: {
        const auto [opener, slot] = l.objectPlace.at(piece);
        out.push_back(opener);
        out.push_back(slot);
        break;
      }
      case PartKind::escape:
        out.push_back(255);
        out.push_back(l.escapeSlot[static_cast<unsigned char>(piece[0])]);
        break;
    }
  }
  return out;
}

[[nodiscard]] std::uint32_t reference(const std::size_t offset, const std::size_t length, const std::size_t state) {
  if (offset >= std::size_t{1} << rel::kMeaningOffsetBits)
    error::fatal("the encoded meanings outgrow the reference's stream offset");
  if (length >= std::size_t{1} << rel::kMeaningLengthBits)
    error::fatal("a meaning encodes to more bytes than a reference's length holds");
  assert(state < (1u << rel::kMeaningStateBits) - 1);
  return static_cast<std::uint32_t>(offset | length << rel::kMeaningOffsetBits |
                                    state << rel::kMeaningStateShift);
}

struct Encoded {
  std::vector<std::uint8_t> stream{};
  std::unordered_map<std::string_view, std::uint32_t> references{};
};

[[nodiscard]] Encoded encode(const Containment& c, const ParseTries& tries, const Alphabet& a, const Layout& l) {
  struct Placed {
    std::size_t offset{}, state{}, dropped{};
    std::vector<Part> parts{};
  };
  std::vector<std::string_view> hosts = c.hosts;
  std::ranges::sort(hosts);
  Encoded e{};
  e.references.reserve(hosts.size() + c.inside.size());
  std::unordered_map<std::string_view, Placed> placed{};
  placed.reserve(c.breaks.size());
  for (const std::string_view host : hosts) {
    const auto breaks = c.breaks.find(host);
    Placed p{.offset = e.stream.size(),
             .parts = parse(host, tries, a, true,
                            breaks == c.breaks.end() ? std::span<const std::size_t>{} : std::span{breaks->second})
                          .parts};
    const std::vector<std::uint8_t> bytes = encodedBytes(host, p.parts, l);
    if (!p.parts.empty() && p.parts.front().kind != PartKind::symbol) {
      p.state = 1 + std::size_t{bytes.front()} - l.firstOpener;
      p.dropped = 1;
    }
    const auto kept = std::span{bytes}.subspan(p.dropped);
    e.stream.append_range(kept);
    e.references[host] = reference(p.offset, kept.size(), p.state);
    if (breaks != c.breaks.end())
      placed.emplace(host, std::move(p));
  }
  for (const auto& [text, in] : c.inside) {
    const Placed& host = placed.at(in.host);
    std::size_t at = 0, byte = 0, part = 0;
    for (; at < in.at; ++part) {
      byte += fullCodeBytes(host.parts[part]);
      at += host.parts[part].length;
    }
    assert(at == in.at);
    const std::size_t first = byte;
    for (; at < in.at + text.size(); ++part) {
      byte += fullCodeBytes(host.parts[part]);
      at += host.parts[part].length;
    }
    assert(at == in.at + text.size());
    // NOTE: A slice at the start of a host uses the same start state to recover any omitted opener.
    e.references[text] = in.at == 0 ? reference(host.offset, byte - host.dropped, host.state)
                                    : reference(host.offset + first - host.dropped, byte - first, 0);
  }
  return e;
}

} // namespace

// NOTE: I couldn't get decoding below about 1.2 ns per stream byte, so I tried giving it fewer bytes to read.
//  WORDS uses leading '|' to mark continued entries. Gen strips those markers and the leading spaces for display.
//  I looked for patterns in the remaining text. Semicolons between senses were too inconsistent to infer.
//  I had one bit to spare in the four-byte reference, so I used it to say whether the meaning ended in ';'.
//  The decoder writes ';', moves on by the flag and writes NUL. That gives the caller the same ending back.
void execution_steps::encoding::encodeMeanings() {
  const auto& image = storage::image;
  const auto texts = distinctMeanings(image);
  const Alphabet a = alphabet(texts);
  const TrainedVocabulary vocabulary = trainVocabulary(texts, a);
  const Layout layout = layOut(a, vocabulary);
  const Containment c = containment(texts);
  auto [stream, references] = encode(c, makeParseTries(a, vocabulary.symbols, vocabulary.objects), a, layout);
  auto [joined, entries] = packEntryText(layout.entryTexts);
  emitter::EncodedMeanings out{
      .stream = std::move(stream), .entries = std::move(entries), .text = std::move(joined), .base = layout.base};
  std::ranges::copy(layout.startBytes, out.startBytes.begin());
  out.dictionaryReferences.reserve(image.dictionaries.size());
  for (const auto& record : image.dictionaries) {
    const std::string_view meaning = textAt(image.meanings, record.meaning);
    const std::uint32_t semicolon = meaning.ends_with(';') ? 1u : 0u;
    out.dictionaryReferences.push_back(references.at(withoutTrailingSemicolon(meaning)) |
                                       semicolon << rel::kMeaningSemicolonShift);
  }
  storage::encodedMeanings = std::move(out);
}
