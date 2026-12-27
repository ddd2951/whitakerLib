// INFO: Sager in a terminal: a line in, its answer out, and an empty line after each answer.
#include "sager.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <unistd.h>

namespace {

using namespace Sager;

std::optional<About> aboutIn(const std::span<char* const> said) {
  if (said.size() % 2 != 0)
    return std::nullopt;

  About about{};
  for (std::size_t each = 0; each < said.size(); each += 2) {
    const auto* const known = std::ranges::find(kAboutNames, std::string_view{said[each]}, &AboutName::name);
    if (known == std::end(kAboutNames))
      return std::nullopt;
    about.*known->says = said[each + 1];
  }
  return about.name.empty() ? std::nullopt : std::optional{about};
}

constexpr std::string_view kUse =
    "sager              for sentences you type yourself\n"
    "sager BOOK         opens a book, and keeps what you do in it\n"
    "sager book NAME [author NAME] [source TEXT] [revision TEXT] [licence TEXT] [format TEXT] < TEXT > BOOK\n"
    "                   makes a book of a text\n"
    "Inside, help shows what you can do.\n";

bool makeBook(const std::span<char* const> said) {
  const auto about = aboutIn(said);
  if (!about) {
    std::cerr << "sager book NAME [author NAME] [source TEXT] [revision TEXT] [licence TEXT] [format TEXT]"
                 " < text > book\n";
    return false;
  }

  const std::string file{std::istreambuf_iterator<char>{std::cin}, {}};
  if (const auto why = whyUnclean(file); !why.empty()) {
    std::cerr << why << '\n';
    return false;
  }

  std::cout << writeBook(*about, plainTextOf(file));
  return true;
}

std::expected<std::string, std::string> readBook(const std::filesystem::path& path) {
  std::error_code wrong{};
  if (!std::filesystem::exists(path, wrong))
    return std::unexpected{"there is no such file"};

  std::ifstream in{path, std::ios::binary};
  // NOTE: A folder opens too, and only fails when it is read.
  if (!in || std::filesystem::is_directory(path, wrong))
    return std::unexpected{"it can't be read"};

  const std::string file{std::istreambuf_iterator<char>{in}, {}};
  if (const auto why = whyUnclean(file); !why.empty())
    return std::unexpected{why};
  auto text = plainTextOf(file);
  if (!isBook(text))
    return std::unexpected{"it is not a book, make one with: sager book NAME < text > book"};
  return text;
}

bool writeWithRightsOf(const std::filesystem::path& old, const std::filesystem::path& file,
                       const std::string_view text) {
  std::error_code wrong{};
  std::ofstream out{file, std::ios::binary};
  if (std::filesystem::exists(old, wrong))
    std::filesystem::permissions(file, std::filesystem::status(old, wrong).permissions(), wrong);
  out << text;
  out.close();
  return out && !wrong;
}

// INFO: Writes the book beside its file first, so the file is never half a book.
bool keep(const Book& book, const std::filesystem::path& file) {
  std::error_code wrong{};
  // INFO: Behind a link, or the link would be replaced and the book left as it was.
  const auto real = std::filesystem::weakly_canonical(file, wrong);
  if (wrong)
    return false;

  auto beside = real;
  beside += ".new";
  if (writeWithRightsOf(real, beside, book.text)) {
    std::filesystem::rename(beside, real, wrong);
    if (!wrong)
      return true;
  }
  std::filesystem::remove(beside, wrong);
  return false;
}

bool answerLines(Book& book, Session& session, const std::string_view file) {
  const bool isTyped = isatty(STDIN_FILENO) != 0;
  // INFO: Not among the answers, so those are the same when they go to a file.
  const auto sayToTyper = [&](const std::string_view text) {
    if (isTyped)
      std::cerr << text;
  };

  sayToTyper("Sager. help shows what you can do, Ctrl+D leaves.\n> ");
  for (std::string line; std::getline(std::cin, line);) {
    const auto before = writtenSentence(session);
    if (line.empty())
      line = "check";
    const auto outcome = run(book, session, line);
    if (std::exchange(book.isChanged, false) && !keep(book, file))
      std::cout << "could not write " << file << '\n';
    printAnswer(book, session, outcome, line, before, std::cout);
    std::cout << std::flush;

    if (isNotOpened(outcome) && !isTyped) {
      std::cerr << kStoppedHere << '\n';
      return false;
    }
    sayToTyper("> ");
  }

  // INFO: Ctrl+D leaves the prompt's line open.
  sayToTyper("\n");
  return true;
}

} // namespace

int main(const int argc, char** const argv) {
  const auto said = std::span<char* const>{argv, std::size_t(argc)}.subspan(1);
  const std::string_view first = said.empty() ? "" : said[0];
  if (first == "help" || first == "--help" || first == "-h") {
    std::cout << kUse;
    return 0;
  }
  if (first == "book")
    return makeBook(said) ? 0 : 1;

  // INFO: Not static, or the program file would have all of it in it.
  const auto session = std::make_unique<Session>();
  Book book{};
  if (said.empty())
    return answerLines(book, *session, {}) ? 0 : 1;

  auto text = readBook(said[0]);
  if (!text) {
    std::cerr << said[0] << ": " << text.error() << '\n';
    return 1;
  }
  book.text = std::move(*text);
  openLast(book, *session);
  return answerLines(book, *session, said[0]) ? 0 : 1;
}
