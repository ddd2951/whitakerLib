#include "readings/format.hpp"
#include "util/file_write.hpp"

int main() { return util::fileWrite("include/latin_generated.hpp", reading_format::kText) ? 0 : 1; }
