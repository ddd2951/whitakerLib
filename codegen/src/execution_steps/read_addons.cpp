#include "execution_steps/steps.hpp"

#include "source/load.hpp"

void execution_steps::addons::readAddons() { source::load<word::AddonsEntry>(); }
