add_executable(whitaker_js module.cpp)
target_link_libraries(whitaker_js PRIVATE whitaker)
target_compile_features(whitaker_js PRIVATE cxx_std_23)
set_target_properties(whitaker_js PROPERTIES OUTPUT_NAME whitaker SUFFIX .mjs
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/npm)
target_link_options(whitaker_js PRIVATE ${WHITAKER_WASM_OPTIONS} -lembind -sEXPORT_NAME=loadWhitakerLib)

configure_file(package.json.in ${CMAKE_BINARY_DIR}/npm/package.json @ONLY)
configure_file(README.md ${CMAKE_BINARY_DIR}/npm/README.md COPYONLY)
configure_file(${PROJECT_SOURCE_DIR}/LICENSE ${CMAKE_BINARY_DIR}/npm/LICENSE COPYONLY)
configure_file(${PROJECT_SOURCE_DIR}/data/source/LICENCE.txt ${CMAKE_BINARY_DIR}/npm/LICENCE-WORDS.txt COPYONLY)
