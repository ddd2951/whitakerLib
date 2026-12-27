# NOTE: The program and the page only include sager.hpp.
add_library(sager_engine STATIC EXCLUDE_FROM_ALL sager.cpp)
target_compile_features(sager_engine PUBLIC cxx_std_23)
target_compile_options(sager_engine PRIVATE ${WHITAKER_WARNINGS})
target_include_directories(sager_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(sager_engine PUBLIC whitaker)

if(NOT EMSCRIPTEN)
    # INFO: A plain build is only the library, so ask for this one with --target sager.
    add_executable(sager EXCLUDE_FROM_ALL terminal.cpp)
    target_compile_options(sager PRIVATE ${WHITAKER_WARNINGS})
    target_link_libraries(sager PRIVATE sager_engine)
    set_target_properties(sager PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
    # INFO: Leaves out what the program does not use of the engine.
    set_target_properties(sager sager_engine PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
endif()
