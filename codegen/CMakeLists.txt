cmake_minimum_required(VERSION 3.28)
project(gen LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(WHITAKER_SUBTREE ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(${WHITAKER_SUBTREE}/cmake/warnings.cmake)

# INFO: What all of gen is compiled with. A target that links these gets the settings, there is nothing to run in them.
# NOTE: -UNDEBUG keeps gen's asserts on, because they check the image.
add_library(gen_options INTERFACE)
target_compile_features(gen_options INTERFACE cxx_std_23)
target_compile_options(gen_options INTERFACE -fno-exceptions -fno-rtti -UNDEBUG -Werror
    ${WHITAKER_WARNINGS} -Wno-shadow)
target_include_directories(gen_options INTERFACE src
    ${WHITAKER_SUBTREE} ${WHITAKER_SUBTREE}/include ${WHITAKER_SUBTREE}/src ${WHITAKER_SUBTREE}/latin)

add_library(gen_reflection INTERFACE)
target_link_libraries(gen_reflection INTERFACE gen_options)
target_compile_features(gen_reflection INTERFACE cxx_std_26)
target_compile_options(gen_reflection INTERFACE -freflection)

add_library(gen_support STATIC
    src/dictionary_form/dictionary.cpp
    src/error/error.cpp
    src/util/file_load.cpp
    src/util/file_write.cpp)
target_link_libraries(gen_support PRIVATE gen_options)

add_library(gen_runtime STATIC
    ${WHITAKER_SUBTREE}/src/search/dictionary_form.cpp
    ${WHITAKER_SUBTREE}/src/search/relationship_image.cpp
    ${WHITAKER_SUBTREE}/src/search/image_loader.cpp)
target_link_libraries(gen_runtime PRIVATE gen_options)

# NOTE: Every file in execution_steps/ is a step. CONFIGURE_DEPENDS looks in the folder again at every build.
file(GLOB GEN_STEPS CONFIGURE_DEPENDS src/execution_steps/*.cpp)
add_library(gen_steps OBJECT ${GEN_STEPS}
    src/word/word.cpp
    src/expand/expand.cpp
    src/expand/common/reading.cpp
    src/emitter/relationship_emitter/string_section.cpp)
target_link_libraries(gen_steps PRIVATE gen_reflection PUBLIC gen_runtime gen_support)

# NOTE: The texts these compare are made while they compile.
set_source_files_properties(src/bindings/main.cpp src/readings/format_main.cpp src/readings/format_test.cpp
    PROPERTIES COMPILE_OPTIONS -fconstexpr-ops-limit=1000000000)

add_executable(gen_image
    src/main.cpp
    src/types/latin_test.cpp
    src/readings/format_test.cpp
    src/readings/tables_test.cpp)
target_link_libraries(gen_image PRIVATE gen_reflection gen_steps)
add_custom_target(image COMMAND gen_image WORKING_DIRECTORY ${WHITAKER_SUBTREE} USES_TERMINAL)

add_custom_target(gen DEPENDS gen_image)

# INFO: A tool that writes checked-in files. write_NAME writes them, and check_NAME, which gen runs, only compares.
function(gen_tool name source)
    add_executable(gen_${name} ${source})
    target_link_libraries(gen_${name} PRIVATE gen_reflection gen_support ${ARGN})
    foreach(mode write check)
        add_custom_target(${mode}_${name} COMMAND gen_${name} --${mode}
            WORKING_DIRECTORY ${WHITAKER_SUBTREE} USES_TERMINAL)
    endforeach()
    add_dependencies(gen check_${name})
endfunction()

gen_tool(source_index stages/source_index/source_index.cpp)
gen_tool(reading_format src/readings/format_main.cpp)
gen_tool(bindings src/bindings/main.cpp)
gen_tool(two_ended src/readings/tables_main.cpp gen_steps)
gen_tool(reading_capacity src/readings/capacity_main.cpp gen_steps)
add_subdirectory(${WHITAKER_SUBTREE}/Sager/gen sager)

# NOTE: These include whitaker.hpp, which has the source counts. Stale counts stop them before they compile, so nothing
#  is written from them. The steps, and the tools with steps, get it from gen_runtime.
foreach(target gen_runtime gen_bindings gen_sager)
    add_dependencies(${target} check_source_index)
endforeach()

if(EXISTS ${WHITAKER_SUBTREE}/data/whitaker.dat)
    add_subdirectory(${WHITAKER_SUBTREE} library EXCLUDE_FROM_ALL)
    add_executable(oracle EXCLUDE_FROM_ALL src/oracle/oracle.cpp)
    target_link_libraries(oracle PRIVATE gen_reflection whitaker)
endif()
