#pragma once

#include "page_nodes.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace Site {

enum class Differs : std::uint32_t {
  text = 1,
  styles = 2,
};

// INFO: from is the Node on screen whose element is taken over, or kNone for a new element.
struct Change {
  std::uint32_t from{kNone};
  std::uint32_t differs{std::to_underlying(Differs::text) | std::to_underlying(Differs::styles)};
};
static_assert(std::has_unique_object_representations_v<Change>);

inline std::optional<std::string_view> textAt(const Page& page, const Node& node) {
  return node.text == kNone ? std::nullopt : std::optional<std::string_view>{page.texts[node.text]};
}

inline std::uint32_t differsIn(const Page& before, const Node& old, const Page& after, const Node& node) {
  std::uint32_t out = 0;
  if (textAt(before, old) != textAt(after, node))
    out |= std::to_underlying(Differs::text);
  if (old.styles != node.styles)
    out |= std::to_underlying(Differs::styles);
  return out;
}

// INFO: For each Node, where the first one after all that is in it stands.
inline std::vector<std::uint32_t> endsOf(const Page& page) {
  std::vector<std::uint32_t> ends(page.nodes.size());
  for (std::size_t at = page.nodes.size(); at-- > 0;) {
    auto end = std::uint32_t(at + 1);
    for (std::uint32_t child = 0; child < page.nodes[at].children; ++child)
      end = ends[end];
    ends[at] = end;
  }
  return ends;
}

inline std::vector<std::uint32_t> childrenOf(const Page& page, const std::span<const std::uint32_t> ends,
                                             const std::uint32_t parent) {
  std::vector<std::uint32_t> children(page.nodes[parent].children);
  auto next = parent + 1;
  for (auto& child : children) {
    child = next;
    next = ends[child];
  }
  return children;
}

struct Comparison {
  const Page& before;
  const Page& after;
  std::vector<std::uint32_t> oldEnds{};
  std::vector<std::uint32_t> newEnds{};
  std::vector<Change> changes{};
};

// INFO: With all that is in them. Events are left out, as their numbers shift on every Page.
inline bool isSame(const Comparison& comparison, const std::uint32_t old, const std::uint32_t node) {
  const auto& [before, after, oldEnds, newEnds, changes] = comparison;
  const auto size = oldEnds[old] - old;
  if (size != newEnds[node] - node)
    return false;

  for (std::uint32_t at = 0; at < size; ++at) {
    const auto& first = before.nodes[old + at];
    const auto& second = after.nodes[node + at];
    if (first.kind != second.kind || first.children != second.children || differsIn(before, first, after, second) != 0)
      return false;
  }
  return true;
}

inline bool takeOverIfSame(Comparison& comparison, const std::uint32_t old, const std::uint32_t node) {
  if (!isSame(comparison, old, node))
    return false;

  const auto size = comparison.newEnds[node] - node;
  for (std::uint32_t at = 0; at < size; ++at)
    comparison.changes[node + at] = {.from = old + at, .differs = 0};
  return true;
}

inline bool canBecome(const Node& old, const Node& node) {
  const bool sharesStyle = old.styles == node.styles || (old.styles & node.styles) != 0;
  return old.kind == node.kind && sharesStyle;
}

inline void takeOver(Comparison& comparison, const std::uint32_t old, const std::uint32_t node) {
  const auto& before = comparison.before;
  const auto& after = comparison.after;
  comparison.changes[node] = {.from = old, .differs = differsIn(before, before.nodes[old], after, after.nodes[node])};

  const auto oldChildren = childrenOf(before, comparison.oldEnds, old);
  const auto newChildren = childrenOf(after, comparison.newEnds, node);
  std::span<const std::uint32_t> olds{oldChildren};
  std::span<const std::uint32_t> news{newChildren};

  // INFO: From both ends, so when one is added in the middle only that one is new.
  while (!olds.empty() && !news.empty() && takeOverIfSame(comparison, olds.front(), news.front())) {
    olds = olds.subspan(1);
    news = news.subspan(1);
  }
  while (!olds.empty() && !news.empty() && takeOverIfSame(comparison, olds.back(), news.back())) {
    olds = olds.first(olds.size() - 1);
    news = news.first(news.size() - 1);
  }

  for (std::size_t at = 0; at < std::min(olds.size(), news.size()); ++at)
    if (canBecome(before.nodes[olds[at]], after.nodes[news[at]]))
      takeOver(comparison, olds[at], news[at]);
}

inline std::vector<Change> changesOf(const Page& before, const Page& after) {
  Comparison comparison{.before = before,
                        .after = after,
                        .oldEnds = endsOf(before),
                        .newEnds = endsOf(after),
                        .changes = std::vector<Change>(after.nodes.size())};
  if (!before.nodes.empty() && !after.nodes.empty() && canBecome(before.nodes[0], after.nodes[0]))
    takeOver(comparison, 0, 0);
  return std::move(comparison.changes);
}

} // namespace Site
