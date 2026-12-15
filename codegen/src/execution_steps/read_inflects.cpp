#include "execution_steps/steps.hpp"

#include "source/load.hpp"

void execution_steps::inflects::readInflects() { source::load<word::InflectsEntry>(); }
