cmake_minimum_required(VERSION 3.28)
project(gen LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(WHITAKER_SUBTREE ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(${WHITAKER_SUBTREE}/cmake/warnings.cmake)

# NOTE: -UNDEBUG keeps gen's asserts on, because they check the image.
set(GEN_OPTIONS -fno-exceptions -fno-rtti -UNDEBUG -Werror
    ${WHITAKER_WARNINGS} ${WHITAKER_WARNINGS_CXX}
    ${WHITAKER_WARNINGS_GNU} ${WHITAKER_WARNINGS_GNU_CXX} -Wno-shadow)

add_library(gen_runtime STATIC
    ${WHITAKER_SUBTREE}/src/search/dictionary_form.cpp
    ${WHITAKER_SUBTREE}/src/search/relationship_image.cpp
    ${WHITAKER_SUBTREE}/src/search/image_loader.cpp)
target_compile_features(gen_runtime PRIVATE cxx_std_23)
target_compile_options(gen_runtime PRIVATE ${GEN_OPTIONS})
target_include_directories(gen_runtime PUBLIC
    ${WHITAKER_SUBTREE} ${WHITAKER_SUBTREE}/include ${WHITAKER_SUBTREE}/src ${WHITAKER_SUBTREE}/latin)

add_library(dictionary_form_reference STATIC src/dictionary_form/dictionary.cpp)
target_compile_features(dictionary_form_reference PRIVATE cxx_std_23)
target_compile_options(dictionary_form_reference PRIVATE ${GEN_OPTIONS})

add_library(gen_file_write STATIC src/util/file_write.cpp)
target_compile_features(gen_file_write PRIVATE cxx_std_23)
target_compile_options(gen_file_write PRIVATE ${GEN_OPTIONS})
target_include_directories(gen_file_write PUBLIC src)

add_library(gen_file_load STATIC src/util/file_load.cpp src/error/error.cpp)
target_compile_features(gen_file_load PRIVATE cxx_std_23)
target_compile_options(gen_file_load PRIVATE ${GEN_OPTIONS})
target_include_directories(gen_file_load PUBLIC src)

add_subdirectory(stages/source_index)
add_dependencies(gen_runtime word_source_config)

include(steps.cmake)
add_library(gen_steps OBJECT ${GEN_STEP_SOURCES})
target_include_directories(gen_steps PRIVATE src)
target_compile_features(gen_steps PRIVATE cxx_std_26)
target_compile_options(gen_steps PRIVATE -freflection ${GEN_OPTIONS})
target_link_libraries(gen_steps PRIVATE gen_runtime dictionary_form_reference gen_file_write)
target_link_libraries(gen_steps PUBLIC gen_file_load)

add_executable(gen_binary
    src/main.cpp
    src/types/latin_test.cpp
    src/readings/format_test.cpp
    src/readings/tables_test.cpp)
set_target_properties(gen_binary PROPERTIES OUTPUT_NAME gen_image)
target_include_directories(gen_binary PRIVATE src)
target_compile_features(gen_binary PRIVATE cxx_std_26)
target_compile_options(gen_binary PRIVATE -freflection ${GEN_OPTIONS})
target_link_libraries(gen_binary PRIVATE gen_steps gen_runtime)

add_custom_target(image COMMAND $<TARGET_FILE:gen_binary> WORKING_DIRECTORY ${WHITAKER_SUBTREE}
    DEPENDS gen_binary USES_TERMINAL)
add_custom_target(gen DEPENDS gen_binary)

function(gen_add_tool name source)
    add_executable(${name} ${source})
    target_include_directories(${name} PRIVATE src)
    target_compile_features(${name} PRIVATE cxx_std_26)
    target_compile_options(${name} PRIVATE -freflection ${GEN_OPTIONS})
    target_link_libraries(${name} PRIVATE ${ARGN} gen_runtime gen_file_write)
endfunction()

gen_add_tool(bindings src/bindings/main.cpp)
set_source_files_properties(src/bindings/main.cpp PROPERTIES COMPILE_OPTIONS -fconstexpr-ops-limit=1000000000)
add_custom_target(write_bindings COMMAND bindings --write WORKING_DIRECTORY ${WHITAKER_SUBTREE}
    DEPENDS bindings USES_TERMINAL)
add_custom_target(check_bindings COMMAND bindings --check WORKING_DIRECTORY ${WHITAKER_SUBTREE}
    DEPENDS bindings USES_TERMINAL)
add_dependencies(gen check_bindings)

gen_add_tool(reading_format src/readings/format_main.cpp)
set_source_files_properties(src/readings/format_main.cpp src/readings/format_test.cpp
    PROPERTIES COMPILE_OPTIONS -fconstexpr-ops-limit=1000000000)
add_custom_target(write_reading_format COMMAND reading_format WORKING_DIRECTORY ${WHITAKER_SUBTREE}
    DEPENDS reading_format USES_TERMINAL)

gen_add_tool(two_ended src/readings/tables_main.cpp gen_steps)
add_custom_target(write_two_ended COMMAND two_ended --write WORKING_DIRECTORY ${WHITAKER_SUBTREE}
    DEPENDS two_ended USES_TERMINAL)
add_custom_target(check_two_ended COMMAND two_ended --check WORKING_DIRECTORY ${WHITAKER_SUBTREE}
    DEPENDS two_ended USES_TERMINAL)
add_dependencies(gen check_two_ended)

gen_add_tool(reading_capacity src/readings/capacity_main.cpp gen_steps)
add_custom_target(write_reading_capacity COMMAND reading_capacity --write WORKING_DIRECTORY ${WHITAKER_SUBTREE}
    DEPENDS reading_capacity USES_TERMINAL)
add_custom_target(check_reading_capacity COMMAND reading_capacity --check WORKING_DIRECTORY ${WHITAKER_SUBTREE}
    DEPENDS reading_capacity USES_TERMINAL)
add_dependencies(gen check_reading_capacity)

if(EXISTS ${WHITAKER_SUBTREE}/data/whitaker.dat)
    add_subdirectory(${WHITAKER_SUBTREE} library EXCLUDE_FROM_ALL)
    add_executable(oracle EXCLUDE_FROM_ALL src/oracle/oracle.cpp)
    target_include_directories(oracle PRIVATE src ${WHITAKER_SUBTREE}/latin)
    target_compile_features(oracle PRIVATE cxx_std_26)
    target_compile_options(oracle PRIVATE -freflection ${GEN_OPTIONS})
    target_link_libraries(oracle PRIVATE whitaker)
endif()
