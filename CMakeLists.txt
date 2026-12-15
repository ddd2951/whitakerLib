cmake_minimum_required(VERSION 3.21)

file(STRINGS include/whitaker.hpp WHITAKER_VERSION_LINE REGEX "^inline constexpr char kVersion")
string(REGEX MATCH "[0-9]+[.][0-9]+[.][0-9]+" WHITAKER_VERSION "${WHITAKER_VERSION_LINE}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS include/whitaker.hpp)
project(whitaker VERSION ${WHITAKER_VERSION} LANGUAGES C CXX)

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
    message(FATAL_ERROR "whitaker builds with GCC or Clang, not ${CMAKE_CXX_COMPILER_ID}")
endif()

include(GNUInstallDirs)
set(CMAKE_CXX_EXTENSIONS OFF)

option(WHITAKER_INSTALL "Generate the install and package rules" ${PROJECT_IS_TOP_LEVEL})
option(WHITAKER_WERROR "Treat warnings as errors" ${PROJECT_IS_TOP_LEVEL})
option(WHITAKER_SANITIZE "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(WHITAKER_BUILD_PYTHON "Build the Python binding; needs pybind11" OFF)
# NOTE: x86-64 CPUs without popcnt (before about 2009) stop with "illegal instruction": build with
#  -DWHITAKER_POPCNT=OFF for them.
option(WHITAKER_POPCNT "Use the popcnt instruction on x86-64" ON)

include(cmake/warnings.cmake)
add_library(whitaker_warnings INTERFACE)

target_compile_options(whitaker_warnings INTERFACE
    $<$<BOOL:${WHITAKER_WERROR}>:-Werror>
    "$<$<COMPILE_LANG_AND_ID:C,GNU,Clang>:${WHITAKER_WARNINGS};${WHITAKER_WARNINGS_C}>"
    "$<$<COMPILE_LANG_AND_ID:CXX,GNU,Clang>:${WHITAKER_WARNINGS};${WHITAKER_WARNINGS_CXX}>"
    "$<$<COMPILE_LANG_AND_ID:C,GNU>:${WHITAKER_WARNINGS_GNU}>"
    "$<$<COMPILE_LANG_AND_ID:CXX,GNU>:${WHITAKER_WARNINGS_GNU};${WHITAKER_WARNINGS_GNU_CXX}>"
    "$<$<COMPILE_LANG_AND_ID:C,Clang>:${WHITAKER_WARNINGS_CLANG}>"
    "$<$<COMPILE_LANG_AND_ID:CXX,Clang>:${WHITAKER_WARNINGS_CLANG}>"
)

add_library(whitaker_internals INTERFACE)
target_compile_features(whitaker_internals INTERFACE cxx_std_23)
target_include_directories(whitaker_internals INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/latin)
if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(WHITAKER_CLANG_OPTION_PREFIX "/clang:")
    target_compile_options(whitaker_internals INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:/EHs-c-;/GR->)
else()
    set(WHITAKER_CLANG_OPTION_PREFIX "")
    target_compile_options(whitaker_internals INTERFACE
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti>)
endif()
if(WHITAKER_POPCNT AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    target_compile_options(whitaker_internals INTERFACE ${WHITAKER_CLANG_OPTION_PREFIX}-mpopcnt)
endif()

function(whitaker_sanitize target)
    if(WHITAKER_SANITIZE)
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined -fno-sanitize-recover=undefined)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
        # NOTE: -z,defs needs Clang's shared sanitizer runtime, and executables must use the same one.
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
            target_link_options(${target} PRIVATE -shared-libsan)
        endif()
    endif()
endfunction()

if(EMSCRIPTEN)
    set(WHITAKER_LIBRARY_TYPE STATIC)
else()
    set(WHITAKER_LIBRARY_TYPE SHARED)
endif()
set(WHITAKER_SOURCES
    src/parse/adverb.cpp
    src/parse/find_readings.cpp
    src/parse/result.cpp
    src/parse/respellings.cpp
    src/parse/trimmed_readings.cpp
    src/parse/word_readings.cpp
    src/search/addon_readings.cpp
    src/search/dictionary_form.cpp
    src/search/embedded_image.cpp
    src/search/relationship_image.cpp
    src/search/syncope_lookup.cpp
    src/whitaker.cpp
    bindings/c/whitaker_c.cpp
)

set(WHITAKER_DATA_IMAGE "${CMAKE_CURRENT_SOURCE_DIR}/data/whitaker.dat")
if(NOT EXISTS "${WHITAKER_DATA_IMAGE}")
    message(FATAL_ERROR "Missing generated lookup data: ${WHITAKER_DATA_IMAGE}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${WHITAKER_DATA_IMAGE}")
file(SHA256 "${WHITAKER_DATA_IMAGE}" WHITAKER_IMAGE_SHA256)
file(CONFIGURE OUTPUT image_checksum.h CONTENT
    "// Generated from data/whitaker.dat by CMakeLists.txt.
#pragma once
#define WHITAKER_IMAGE_SHA256 \"${WHITAKER_IMAGE_SHA256}\"
")
set_source_files_properties(src/search/embedded_image.cpp PROPERTIES OBJECT_DEPENDS "${WHITAKER_DATA_IMAGE}")
# NOTE: Decoding every grammar takes Clang 4M to 8M steps against its default of 1M. GCC's default is enough.
set_property(SOURCE src/search/embedded_image.cpp APPEND PROPERTY
    COMPILE_OPTIONS $<$<CXX_COMPILER_ID:Clang>:${WHITAKER_CLANG_OPTION_PREFIX}-fconstexpr-steps=33554432>)

function(whitaker_library name type)
    add_library(${name} ${type} ${WHITAKER_SOURCES})
    target_compile_definitions(${name} PRIVATE WHITAKER_EMBEDDED_FRAME WHITAKER_BUILDING)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(${name} PRIVATE $<BUILD_INTERFACE:whitaker_warnings> $<BUILD_INTERFACE:whitaker_internals>)
endfunction()

whitaker_library(whitaker ${WHITAKER_LIBRARY_TYPE})
add_library(Whitaker::whitaker ALIAS whitaker)
set_target_properties(whitaker PROPERTIES SOVERSION ${PROJECT_VERSION_MAJOR} VERSION ${PROJECT_VERSION})
target_include_directories(whitaker PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/bindings/c>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

if(NOT WIN32)
    target_compile_options(whitaker PRIVATE -fvisibility=hidden $<$<COMPILE_LANGUAGE:CXX>:-fvisibility-inlines-hidden>)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(whitaker PRIVATE -fno-semantic-interposition)
    target_link_options(whitaker PRIVATE
        "LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/src/exports.map"
        "LINKER:-z,defs"
        "LINKER:-z,relro"
        "LINKER:-z,now"
    )
    set_property(TARGET whitaker APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/exports.map")
endif()
whitaker_sanitize(whitaker)

if(EMSCRIPTEN)
    set(WHITAKER_WASM_OPTIONS
        --no-entry -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sFILESYSTEM=0)
    # NOTE: WHITAKER_TRACE changes the readings' layout, so the traced build is a second library.
    whitaker_library(whitaker_traced STATIC)
    target_compile_definitions(whitaker_traced PRIVATE WHITAKER_TRACE)
    target_include_directories(whitaker_traced PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/bindings/c)
    add_subdirectory(web_reader)
    add_subdirectory(bindings/js)
endif()

if(WHITAKER_BUILD_PYTHON)
    add_subdirectory(bindings/python)
endif()

if(WHITAKER_INSTALL)
    include(cmake/install.cmake)
endif()
