// INFO: The JavaScript module: the helpers the generated code uses, and the generated code.
#include <whitaker.hpp>

#include <emscripten/bind.h>
#include <emscripten/em_js.h>

#include <bit>
#include <cstddef>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>

EM_JS_DEPS(whitaker, "$UTF8ToString,$Emval");
// INFO: Reads the struct at at in the module's memory as a plain object, in one call into JavaScript. layout is
//  the generated layout() of its type.
// clang-format off: JavaScript
EM_JS(emscripten::EM_VAL, readStruct, (emscripten::EM_VAL layout, const void* at), {
  // NOTE: Each layout is made into a reader once and kept on it. The readers look at HEAP* each time they run, as
  //  memory can grow.
  const number = (bytes, signed) =>
      bytes == 1   ? (signed ? (at) => HEAP8[at] : (at) => HEAPU8[at])
      : bytes == 2 ? (signed ? (at) => HEAP16[at >> 1] : (at) => HEAPU16[at >> 1])
                   : (signed ? (at) => HEAP32[at >> 2] : (at) => HEAPU32[at >> 2]);
  const reader = (field) => {
    switch (field.kind) {
    case 'number': return number(field.bytes, field.signed);
    case 'flag': return (at) => HEAPU8[at] != 0;
    case 'named': { const names = field.names; return (at) => names[HEAPU8[at]]; }
    case 'pointedText': return (at) => HEAPU32[at >> 2] ? UTF8ToString(HEAPU32[at >> 2]) : null;
    case 'chars': { const size = field.size; return (at) => UTF8ToString(at, size); }
    case 'nested': return compile(field.fields);
    case 'bits': {
      const shift = field.shift, width = field.width, mask = (1 << width) - 1, as = field.as;
      const bits = (at) => {
        let raw = 0;
        for (let i = 0; i * 8 < shift + width; ++i)
          raw |= HEAPU8[at + i] << (i * 8);
        return (raw >>> shift) & mask;
      };
      return as.kind == 'named' ? (at) => as.names[bits(at)] : as.kind == 'flag' ? (at) => bits(at) != 0 : bits;
    }
    }
  };
  const compile = (fields) => fields.read || (fields.read = (() => {
    const readers = fields.map((field) => {
      const at = field.at;
      if (field.kind != 'list') {
        const read = reader(field);
        return (base) => read(base + at);
      }
      const item = reader(field.item), count = number(field.countBytes, false), countAt = field.countAt;
      const stride = field.stride;
      return (base) => {
        const out = new Array(count(base + countAt));
        for (let i = 0; i < out.length; ++i)
          out[i] = item(base + at + i * stride);
        return out;
      };
    });
    const names = fields.map((field) => field.name);
    return (base) => {
      const out = {};
      for (let i = 0; i < names.length; ++i)
        out[names[i]] = readers[i](base);
      return out;
    };
  })());
  return Emval.toHandle(compile(Emval.toValue(layout))(at));
});
// clang-format on

namespace {

using emscripten::class_;
using emscripten::function;
using emscripten::optional_override;
using emscripten::val;

[[nodiscard]] val text(const char* const value) { return value != nullptr ? val(std::string(value)) : val::null(); }

[[nodiscard]] val read(const val& layout, const void* const at) {
  return val::take_ownership(readStruct(layout.as_handle(), at));
}

[[nodiscard]] val field(const char* const name, const std::size_t at, const char* const kind) {
  auto out = val::object();
  out.set("name", name);
  out.set("at", at);
  out.set("kind", kind);
  return out;
}

template <typename T> [[nodiscard]] val number(const char* const name, const std::size_t at) {
  static_assert(sizeof(T) <= 4);
  auto out = field(name, at, "number");
  out.set("bytes", sizeof(T));
  out.set("signed", std::is_signed_v<T>);
  return out;
}

[[nodiscard]] val flag(const char* const name, const std::size_t at) { return field(name, at, "flag"); }

// INFO: A bit-field, read as a value of its type.
// NOTE: Where its bits sit depends on the compiler, so this build finds them by setting them all.
template <typename Owner, typename Set>
[[nodiscard]] val bits(const char* const name, const Set set, const unsigned width, const val& as) {
  Owner owner{};
  set(owner);
  unsigned char bytes[sizeof(Owner)]{};
  std::memcpy(bytes, &owner, sizeof(Owner));
  std::size_t first = 0;
  while (bytes[first] == 0)
    ++first;
  auto out = field(name, first, "bits");
  out.set("shift", std::countr_zero(bytes[first]));
  out.set("width", width);
  out.set("as", as);
  return out;
}

// INFO: A one-byte enum, read by its name. A byte that is no enumerator reads "?", as enumName gives.
template <typename Enum> [[nodiscard]] val named(const char* const name, const std::size_t at);

// INFO: The enumerator a name gives, as enumName spells it. A name that is no enumerator gives 255, which no enum
//  the bindings take has, so the library answers InvalidArgument.
template <typename Enum> [[nodiscard]] Enum enumOf(const std::string& name);

[[nodiscard]] val pointedText(const char* const name, const std::size_t at) { return field(name, at, "pointedText"); }

[[nodiscard]] val chars(const char* const name, const std::size_t at, const std::size_t size) {
  auto out = field(name, at, "chars");
  out.set("size", size);
  return out;
}

[[nodiscard]] val nested(const char* const name, const std::size_t at, const val& fields) {
  auto out = field(name, at, "nested");
  out.set("fields", fields);
  return out;
}

[[nodiscard]] val list(const char* const name, const std::size_t at, const std::size_t stride,
                       const std::size_t countAt, const std::size_t countBytes, const val& item) {
  auto out = field(name, at, "list");
  out.set("stride", stride);
  out.set("countAt", countAt);
  out.set("countBytes", countBytes);
  out.set("item", item);
  return out;
}

#include "whitaker_generated.inc"

template <typename Enum> Enum enumOf(const std::string& name) {
  static_assert(sizeof(Enum) == 1);
  for (unsigned v = 0; v < 255; ++v)
    if (name == enumName(static_cast<Enum>(v)))
      return static_cast<Enum>(v);
  return static_cast<Enum>(255);
}

template <typename Enum> val named(const char* const name, const std::size_t at) {
  static_assert(sizeof(Enum) == 1);
  static const val names = [] {
    auto out = val::array();
    for (unsigned v = 0; v < 256; ++v)
      out.set(v, enumName(static_cast<Enum>(v)));
    return out;
  }();
  auto out = field(name, at, "named");
  out.set("names", names);
  return out;
}

} // namespace
