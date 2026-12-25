set(WHITAKER_SITE ${CMAKE_BINARY_DIR}/site)

add_executable(whitaker_wasm page.cpp)
target_link_libraries(whitaker_wasm PRIVATE whitaker)
target_compile_features(whitaker_wasm PRIVATE cxx_std_23)
set_target_properties(whitaker_wasm PROPERTIES OUTPUT_NAME whitaker)

add_executable(whitaker_inspector_wasm glue.cpp)
target_link_libraries(whitaker_inspector_wasm PRIVATE whitaker_traced)
target_include_directories(whitaker_inspector_wasm PRIVATE ../include ../src ../latin)
target_compile_options(whitaker_inspector_wasm PRIVATE ${WHITAKER_WARNINGS} -fno-exceptions -fno-rtti)
target_compile_features(whitaker_inspector_wasm PRIVATE cxx_std_26)
target_compile_definitions(whitaker_inspector_wasm PRIVATE WHITAKER_TRACE)
set_target_properties(whitaker_inspector_wasm PROPERTIES OUTPUT_NAME inspector)

foreach(target whitaker_wasm whitaker_inspector_wasm)
    set_target_properties(${target} PROPERTIES SUFFIX .mjs RUNTIME_OUTPUT_DIRECTORY ${WHITAKER_SITE})
    target_link_options(${target} PRIVATE ${WHITAKER_WASM_OPTIONS} -sEXPORT_NAME=loadWhitaker
        -sEXPORTED_RUNTIME_METHODS=cwrap,lengthBytesUTF8,stringToUTF8)
endforeach()
target_link_options(whitaker_wasm PRIVATE -sEXPORTED_FUNCTIONS=_read_text,_word,_lookup,_api,_malloc,_free)
set(WHITAKER_INSPECTOR_EXPORTS _inspector_load _inspector_select _inspector_view _inspector_time _malloc _free)
list(JOIN WHITAKER_INSPECTOR_EXPORTS "," WHITAKER_INSPECTOR_EXPORTS)
target_link_options(whitaker_inspector_wasm PRIVATE -sEXPORTED_FUNCTIONS=${WHITAKER_INSPECTOR_EXPORTS})

foreach(file index.html style.css documentation.css icon.svg books.json sitemap.xml api.js debug.js dom.js
        finder.js head.js library.js numbers.js page.js panes.js popup.js reading-library.js sentence.js
        tei.js text.js wasm.js windows.js)
    configure_file(site/${file} ${WHITAKER_SITE}/${file} COPYONLY)
endforeach()

# NOTE: The documentation pages need markdown-it-py. Python3_EXECUTABLE names a Python that has it (pages.yml).
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(WHITAKER_DOCUMENTATION ${WHITAKER_SITE}/documentation/index.html ${WHITAKER_SITE}/documentation/codegen/index.html)
add_custom_command(OUTPUT ${WHITAKER_DOCUMENTATION}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/documentation.py
        --source ${PROJECT_SOURCE_DIR} --site ${WHITAKER_SITE}
    DEPENDS documentation.py ${PROJECT_SOURCE_DIR}/README.md ${PROJECT_SOURCE_DIR}/codegen/README.md
    COMMENT "Writing the documentation pages from the READMEs")
add_custom_target(documentation ALL DEPENDS ${WHITAKER_DOCUMENTATION})

add_executable(whitaker_sentence_wasm ../bindings/js/module.cpp sentence_rules.cpp)
target_link_libraries(whitaker_sentence_wasm PRIVATE whitaker)
target_compile_features(whitaker_sentence_wasm PRIVATE cxx_std_23)
set_target_properties(whitaker_sentence_wasm PROPERTIES OUTPUT_NAME sentence SUFFIX .mjs
    RUNTIME_OUTPUT_DIRECTORY ${WHITAKER_SITE})
target_link_options(whitaker_sentence_wasm PRIVATE ${WHITAKER_WASM_OPTIONS} -lembind -sDYNAMIC_EXECUTION=0)

foreach(file enrolled_rules.mjs nominal_agreement.mjs pair_rule.mjs)
    configure_file(grammar/rules/${file} ${WHITAKER_SITE}/grammar/rules/${file} COPYONLY)
endforeach()
