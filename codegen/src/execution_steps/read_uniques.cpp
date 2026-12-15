#include "execution_steps/steps.hpp"

#include "source/load.hpp"

void execution_steps::uniques::readUniques() { source::load<word::UniquesEntry>(); }
