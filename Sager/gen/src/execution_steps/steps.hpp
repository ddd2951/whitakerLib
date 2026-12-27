#pragma once

// INFO: The library's runner runs these, as it finds this file in place of its own.
#include "execution_steps/tags.hpp"
#include "storage/commands.hpp"
#include "storage/names.hpp"

namespace execution_steps::values {

// INFO: Field and readingBits, from the members of latin::Analysis.
void writeFields();

// INFO: The names that stand in brackets, as in Belgae[nominative plural], and those of the columns.
void writeValueNames();

[[ = tag::Writes{^^storage::names} ]] void readNames();

} // namespace execution_steps::values

namespace execution_steps::commands {

// INFO: Every function in Sager::commands. The build stops at an argument a line can't give.
[[ = tag::Writes{^^storage::commands} ]] void readCommands();

[[ = tag::Reads{^^storage::commands} ]] void writeCommandRunner();

[[
  = tag::Reads{^^storage::commands},
  = tag::Reads{^^storage::names}
]] void writeManual();

} // namespace execution_steps::commands
