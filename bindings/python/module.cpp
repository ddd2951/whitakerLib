// INFO: The Python module: the helpers the generated code uses, and the generated code.
#include <whitaker.hpp>

#include <pybind11/pybind11.h>

#include <array>
#include <utility>

namespace py = pybind11;

namespace {

[[nodiscard]] py::object text(const char* const value) {
  return value != nullptr ? py::object(py::str(value)) : py::none();
}

// NOTE: A struct reaches Python as a SimpleNamespace of copies: `form.stemSpelling`, and it prints its fields.
// NOTE: Called through the C API: pybind11's `**fields` copies the dict on every call, and a detail makes five.
[[nodiscard]] py::object record(const py::dict& fields) {
  static const py::handle simpleNamespace = py::object(py::module_::import("types").attr("SimpleNamespace")).release();
  static const py::handle noArguments = py::tuple().release();
  return py::reinterpret_steal<py::object>(PyObject_Call(simpleNamespace.ptr(), noArguments.ptr(), fields.ptr()));
}

// NOTE: Each enumerator's Python value is made once and kept for the module's life: pybind11 makes a new one on
//  every cast.
template <class Enum> [[nodiscard]] py::object enumValue(const Enum value) {
  static_assert(sizeof(Enum) == 1);
  static auto* const made = new std::array<py::object, 256>{};
  py::object& slot = (*made)[std::to_underlying(value)];
  if (!slot)
    slot = py::cast(value);
  return slot;
}

#include "whitaker_generated.inc"

} // namespace

PYBIND11_MODULE(whitakerlib, m) { bindGenerated(m); }
