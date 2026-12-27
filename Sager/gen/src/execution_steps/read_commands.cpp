#include "execution_steps/steps.hpp"

#include "util/reflect_util.hpp"
#include "../../../command.hpp"

#include <meta>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using std::meta::info;

consteval std::vector<info> functionsIn(const info scope) {
  std::vector<info> out{};
  for (const info member : std::meta::members_of(scope, std::meta::access_context::unchecked()))
    if (std::meta::is_function(member))
      out.push_back(member);
  return out;
}

struct Kind {
  const char* written{};
  const char* find{};
  const char* give{};
};

struct KindOfType {
  info type{};
  Kind kind{};
};

constexpr KindOfType kKinds[] = {
    {^^Sager::Options, {" number", "numbersIn(*rest)", "*found"}},
    {^^Sager::Readings, {" word[readings]", "readingsIn(passage, world, *rest, WithRole::remove)", "readingsOf(*found)"}},
    {^^Sager::ReadingsToKeep,
     {" word[readings]", "readingsIn(passage, world, *rest, WithRole::keep)", "{readingsOf(*found)}"}},
    {^^Sager::Match, {" word word case", "matchIn(passage, *rest)", "*found"}},
    {^^Sager::NamedWords, {" words", "namedWordsIn(passage, *rest)", "*found"}},
    {^^Sager::Gloss, {" word text", "glossIn(passage, *rest)", "*found"}},
    {^^Sager::ArcLink, {" word word over", "tieIn(passage, *rest)", "*found"}},
};

consteval std::optional<Kind> kindOf(const info type) {
  for (const auto& each : kKinds)
    if (std::meta::is_same_type(each.type, type))
      return each.kind;
  return {};
}

template <info Parameter> types::Argument argumentOf() {
  constexpr auto name = std::meta::identifier_of(Parameter);
  constexpr auto type = std::meta::remove_cv(std::meta::type_of(Parameter));
  if constexpr (std::meta::is_reference_type(type)) {
    return {.give = std::string{name}};
  } else if constexpr (std::meta::is_same_type(type, ^^std::string_view)) {
    return {.written = " " + std::string{name}, .give = "*rest"};
  } else {
    constexpr auto kind = kindOf(type);
    static_assert(kind.has_value(), "a line can't give a command an argument of this type: see kKinds");
    return {.written = kind->written, .find = kind->find, .give = kind->give};
  }
}

template <info Scope> void read(std::vector<types::Command>& out) {
  template for (constexpr info function : std::define_static_array(functionsIn(Scope))) {
    constexpr auto man = util::tag<Sager::tag::Man>(function);
    static_assert(man.has_value(), "every command needs its SAGER_MAN");
    types::Command command{.name = std::meta::identifier_of(function),
                           .use = std::string{std::meta::identifier_of(function)},
                           .says = man->says};
    template for (constexpr info parameter : std::define_static_array(std::meta::parameters_of(function))) {
      command.arguments.push_back(argumentOf<parameter>());
      command.use += command.arguments.back().written;
      command.changesWorld |= std::meta::is_same_type(std::meta::type_of(parameter), ^^Sager::World&);
    }
    out.push_back(command);
  }
}

} // namespace

void execution_steps::commands::readCommands() { read<^^Sager::commands>(storage::commands); }
