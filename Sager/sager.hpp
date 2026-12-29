#pragma once

#include "book.hpp"
#include "filter.hpp"
#include "grammar.hpp"
#include "line.hpp"
#include "outcome.hpp"
#include "text.hpp"
#include "world.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <span>
#include <string>
#include <string_view>

// INFO: The system is inspired by Johannes Sager's Tabulae in grammaticam Thomae Linacri, published in Basel in 1560.
//
//  Sager works like a terminal. You give it a line and get an Outcome back. If the line doesn't run, nothing has
//  changed. You can jump to an earlier line, but it goes one way. Do something there, and you overwrite forward.
//
//  You own the Book and the Session. What you get back is good until the next call that takes the Session without
//  const.
//
//  preview and eachFit only try things. A Fit of one word has it twice, and left is only right for its own words.
namespace Sager {

Outcome run(Book& book, Session& session, std::string_view line);

void openLast(const Book& book, Session& session);

const World* preview(Session& session, std::string_view line);

std::string writtenSentence(const Session& session);

void printAnswer(const Book& book, Session& session, const Outcome& outcome, std::string_view line,
                 std::string_view sentenceBefore, std::ostream& out);

std::string_view glossOf(const Session& session, std::size_t word);

struct Fit {
  std::array<std::size_t, 2> words{};
  std::size_t taken{};
  const World& left;
};

void eachFit(Session& session, std::span<const Columns> roles, WithRole with, Requirement agreement,
             const std::function<bool(const Fit&)>& visit);

struct WrittenSentence {
  const Passage& passage;
  std::span<const std::string_view> glosses{};
  std::span<const Skip> skips{};
  bool endsParagraph{};
};

WrittenSentence sentenceAt(const Book& book, Session& session, std::size_t at);

struct ManualPage {
  std::string_view name{};
  std::string_view use{};
  std::string_view says{};
};

std::span<const ManualPage> manual();

void printPages(std::span<const ManualPage> pages, std::ostream& out);

} // namespace Sager
