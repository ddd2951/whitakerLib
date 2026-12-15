#include "execution_steps/steps.hpp"

#include "source/licence.hpp"
#include "storage/image.hpp"

void execution_steps::finish_image_data::writeLicence() {
  storage::image.licence = source::licence<source::Whitaker>();
}
