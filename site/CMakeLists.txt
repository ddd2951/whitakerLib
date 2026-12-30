set(SITE ${CMAKE_BINARY_DIR}/site)

add_executable(site door.cpp find_single_word.cpp user_storage.cpp)
set_source_files_properties(door.cpp PROPERTIES OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/gallic_war.book)
target_link_libraries(site PRIVATE sager_engine whitaker_wasm)
set_target_properties(site PROPERTIES OUTPUT_NAME site_module SUFFIX .mjs RUNTIME_OUTPUT_DIRECTORY ${SITE})
target_link_options(site PRIVATE -sDYNAMIC_EXECUTION=0)

foreach(file index.html colours.css day.css style.css day_or_night.js site.js browser_shelf.js keep_books.js
        keep_treebank.js icon.svg documentation.css)
    configure_file(${file} ${SITE}/${file} COPYONLY)
endforeach()

# NOTE: Needs markdown-it-py and mdit-py-plugins. Python3_EXECUTABLE names a Python that has them.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_target(documentation ALL
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/documentation.py
        --source ${PROJECT_SOURCE_DIR} --site ${SITE}
    COMMENT "Writing the documentation pages")

add_custom_target(offline ALL
    COMMAND ${CMAKE_COMMAND} -DSITE=${SITE} -P ${CMAKE_CURRENT_SOURCE_DIR}/offline.cmake
    COMMENT "Listing the files the page keeps to open offline")
add_dependencies(offline site documentation)
