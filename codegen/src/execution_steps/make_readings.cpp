#include "execution_steps/steps.hpp"

#include "storage/kept.hpp"

#include "expand/common/reading.hpp"
#include "expand/facts/readings.hpp"

expand::Readings expand::readings(const Forms& listed) {
  Readings readings{};
  readings.readings.reserve(listed.forms.size());
  for (const Form& form : listed.forms)
    readings.readings.push_back(readingOf(form.origin));
  return readings;
}

void execution_steps::expansion::makeReadings() {
  using expand::readings;
  using storage::kept;
  kept.readings = readings(kept.forms);
}
