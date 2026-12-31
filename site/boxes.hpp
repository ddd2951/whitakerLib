#pragma once

#include "page_nodes.hpp"

#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>

namespace Site {

// NOTE: A Node only gets children until something is added outside it, as they have to follow it.
inline std::uint32_t add(Page& page, const std::uint32_t parent, const Node& node) {
  if (parent != kNone)
    ++page.nodes[parent].children;
  page.nodes.push_back(node);
  return std::uint32_t(page.nodes.size() - 1);
}

inline void addCopy(Page& page, const std::uint32_t parent, const Page& from) {
  const auto texts = std::uint32_t(page.texts.size());
  const auto events = std::uint32_t(page.events.size());
  ++page.nodes[parent].children;
  for (auto node : from.nodes) {
    node.text += node.text == kNone ? 0 : texts;
    node.event += node.event == kNone ? 0 : events;
    page.nodes.push_back(node);
  }
  page.texts.insert(page.texts.end(), from.texts.begin(), from.texts.end());
  page.events.insert(page.events.end(), from.events.begin(), from.events.end());
}

inline std::uint32_t box(Page& page, const std::uint32_t parent, const StyleBits styles,
                         const std::uint32_t event = kNone) {
  return add(page, parent, {.kind = Kind::div, .event = event, .styles = styles});
}

inline void textLine(Page& page, const std::uint32_t parent, const std::string_view text, const StyleBits styles = {}) {
  add(page, parent, {.kind = Kind::div, .text = putText(page, std::string{text}), .styles = styles});
}

inline void span(Page& page, const std::uint32_t parent, const std::string_view text, const StyleBits styles = {}) {
  add(page, parent, {.kind = Kind::span, .text = putText(page, std::string{text}), .styles = styles});
}

// NOTE: Does not own its label, so draw it in the same go as it is made.
struct Button {
  std::string_view label{};
  Event event{};
  bool isOn{};
  StyleBits styles{};
};

inline void button(Page& page, const std::uint32_t parent, const Button& button) {
  add(page, parent,
      {.kind = Kind::button,
       .text = putText(page, std::string{button.label}),
       .event = putEvent(page, button.event),
       .styles = button.styles | (button.isOn ? stylesOf(Style::on) : StyleBits{})});
}

inline void buttonRow(Page& page, const std::uint32_t parent, const std::initializer_list<Button> buttons) {
  const auto row = box(page, parent, stylesOf(Style::siteButtons));
  for (const auto& each : buttons)
    button(page, row, each);
}

} // namespace Site
