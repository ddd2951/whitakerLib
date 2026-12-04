# INFO: The whitakerlib JavaScript module.
#  - Emscripten on PATH: source ~/emsdk/emsdk_env.sh
#  - configure: emcmake cmake -S . -B build-wasm -DCMAKE_BUILD_TYPE=Release
#  - build into build-wasm/npm: cmake --build build-wasm --target whitaker_js
add_executable(whitaker_js module.cpp)
target_link_libraries(whitaker_js PRIVATE whitaker)
target_compile_features(whitaker_js PRIVATE cxx_std_23)
set_target_properties(whitaker_js PROPERTIES OUTPUT_NAME whitaker SUFFIX .mjs
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/npm)
target_link_options(whitaker_js PRIVATE
    --no-entry
    -lembind
    -sMODULARIZE
    -sEXPORT_ES6
    -sEXPORT_NAME=loadWhitakerLib
    -sENVIRONMENT=web,node
    -sALLOW_MEMORY_GROWTH
    -sFILESYSTEM=0
)

# NOTE: Pack it as `npm pack ./build-wasm/npm`: without ./, npm reads the path as a GitHub repository.
configure_file(package.json.in ${CMAKE_BINARY_DIR}/npm/package.json @ONLY)
configure_file(README.md ${CMAKE_BINARY_DIR}/npm/README.md COPYONLY)
configure_file(${PROJECT_SOURCE_DIR}/LICENSE ${CMAKE_BINARY_DIR}/npm/LICENSE COPYONLY)
configure_file(${PROJECT_SOURCE_DIR}/data/source/LICENCE.txt ${CMAKE_BINARY_DIR}/npm/LICENCE-WORDS.txt COPYONLY)
