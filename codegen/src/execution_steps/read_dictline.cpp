#include "execution_steps/steps.hpp"

#include "source/load.hpp"

void execution_steps::dictline::readDictline() { source::load<word::DictlineEntry>(); }
