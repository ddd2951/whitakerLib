// INFO: Tells us where the current generation differs from a previous accepted generation.
// TODO: The plan is that this oracle expands out and takes the shape of the pre-0.4.1 oracle that was used to reach
//  agreement with Ada. Instead of patching the other over, I figured it deserved a full rebuild, and it should
//  rightfully be a part of codegen moving forward. For this not to become a major delay, it is on purpose left thin
//  and a bit on the weaker side, so it's honest about needing to be remade.
// NOTE: For now it only reports whether every single word of the given books matches. It does nothing else, and it
//  does not verify itself yet. Its rewrite comes together with the first planned fixes to WORDS' readings, which
//  will also show better what it has to report, what it has to check, and in what way it's easy and nice to work
//  with.
//
//   oracle <books>                   every word of the books, one line each, with every field of every reading
//   oracle <books> <other oracle>    the same from both libraries, and each word whose line differs
//  Every file under <books> is read as words: keep only the books there. Words are runs of ASCII letters, so
//  marked Latin (amō, cæsar) splits into pieces. Exits 0 when every word matches, 1 when any differs, 2 when the
//  comparison could not be made.
#include "util/reflect_util.hpp"

#include <whitaker.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

// INFO: Every distinct word of every file under the folder, sorted; none when the folder or a file can't be read.
static std::optional<std::set<std::string>> wordsOf(const std::filesystem::path& books) {
  std::set<std::string> words{};
  std::error_code error{};
  for (std::filesystem::recursive_directory_iterator it(books, error), end; !error && it != end; it.increment(error)) {
    if (!it->is_regular_file())
      continue;
    std::ifstream file(it->path());
    if (!file) {
      std::cerr << "cannot read " << it->path().string() << '\n';
      return std::nullopt;
    }
    std::string word{};
    for (const char c : std::string{std::istreambuf_iterator<char>(file), {}}) {
      if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
        word += c;
      } else if (!word.empty()) {
        words.insert(word);
        word.clear();
      }
    }
    if (!word.empty())
      words.insert(word);
  }
  if (error) {
    std::cerr << "cannot read " << books.string() << ": " << error.message() << '\n';
    return std::nullopt;
  }
  if (words.empty()) {
    std::cerr << "no words in " << books.string() << '\n';
    return std::nullopt;
  }
  return words;
}

// INFO: The word and every field of every reading, in the library's order.
static std::string lineOf(whitaker::Result& result, const std::string& word) {
  std::string line = word;
  if (whitaker::analyze(result, word) != whitaker::Status::ok)
    return line + "\tfailed";
  const whitaker::WordId id{0};
  if (whitaker::trimmed(result, id))
    line += "\ttrimmed";
  for (std::size_t r = 0; r < whitaker::readingCount(result, id); ++r) {
    const auto detail = whitaker::detail(result, id, r);
    line += '\t';
    template for (constexpr auto member : util::kMembers<whitaker::ReadingDetail>) {
      const auto& value = detail.[:member:];
      line += std::meta::identifier_of(member);
      line += '=';
      if constexpr (std::is_array_v<std::remove_cvref_t<decltype(value)>>) {
        for (std::size_t a = 0; a < detail.addonCount; ++a)
          line += util::describe(value[a]);
      } else if constexpr (std::is_pointer_v<std::remove_cvref_t<decltype(value)>>) {
        line += value == nullptr ? "null" : util::describe(std::string_view{value});
      } else {
        line += util::describe(value);
      }
      line += ' ';
    }
  }
  return line;
}

static std::vector<std::string> linesOf(const std::set<std::string>& words) {
  whitaker::Result result{};
  std::vector<std::string> lines{};
  for (const auto& word : words)
    lines.push_back(lineOf(result, word));
  return lines;
}

// INFO: A path as one shell word: in single quotes, each ' as '\''.
static std::string quoted(const std::string& path) {
  std::string out = "'";
  for (const char c : path)
    out += c == '\'' ? std::string{"'\\''"} : std::string{c};
  return out + "'";
}

// INFO: The word a line is about: everything before its first tab.
static std::string spellingOf(const std::string& line) { return line.substr(0, line.find('\t')); }

// INFO: The other library's lines by word: its own oracle, run on the same books. None when it does not finish well.
static std::optional<std::map<std::string, std::string>> otherLinesOf(const std::string& other,
                                                                     const std::string& books) {
  FILE* const pipe = popen((quoted(other) + ' ' + quoted(books)).c_str(), "r");
  if (pipe == nullptr)
    return std::nullopt;
  std::map<std::string, std::string> lines{};
  std::string line{};
  for (int c = std::fgetc(pipe); c != EOF; c = std::fgetc(pipe)) {
    if (c != '\n') {
      line += static_cast<char>(c);
      continue;
    }
    lines.emplace(spellingOf(line), line);
    line.clear();
  }
  if (!line.empty())
    lines.emplace(spellingOf(line), line);
  if (const int status = pclose(pipe); status != 0) {
    std::cerr << "the other oracle failed (status " << status << ")\n";
    return std::nullopt;
  }
  return lines;
}

int main(const int argc, char** const argv) {
  if (argc != 2 && argc != 3) {
    std::cerr << "usage: oracle <books> [<other oracle>]\n";
    return 2;
  }
  const auto words = wordsOf(argv[1]);
  if (!words)
    return 2;
  const auto lines = linesOf(*words);
  if (argc == 2) {
    for (const auto& line : lines)
      std::cout << line << '\n';
    return 0;
  }
  auto other = otherLinesOf(argv[2], argv[1]);
  if (!other)
    return 2;
  std::size_t differ = 0;
  for (const auto& line : lines) {
    const auto found = other->find(spellingOf(line));
    if (found == other->end()) {
      std::cout << "+ " << line << "\n  (the other oracle does not have this word)\n";
      ++differ;
    } else {
      if (found->second != line) {
        std::cout << "- " << found->second << "\n+ " << line << '\n';
        ++differ;
      }
      other->erase(found);
    }
  }
  for (const auto& [word, line] : *other) {
    std::cout << "- " << line << "\n  (only the other oracle has this word)\n";
    ++differ;
  }
  if (differ == 0)
    std::cout << "every one of " << lines.size() << " words matches\n";
  else
    std::cout << differ << " of " << lines.size() << " words differ\n";
  return differ == 0 ? 0 : 1;
}
