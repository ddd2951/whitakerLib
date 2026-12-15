add_executable(source_index source_index.cpp)
target_include_directories(source_index PRIVATE ${WHITAKER_SUBTREE}/codegen/src ${WHITAKER_SUBTREE}/include
    ${WHITAKER_SUBTREE}/latin)
target_compile_features(source_index PRIVATE cxx_std_26)
target_compile_options(source_index PRIVATE -freflection ${GEN_OPTIONS})
target_link_libraries(source_index PRIVATE gen_file_load gen_file_write)

set(WORD_SOURCE_CONFIG ${WHITAKER_SUBTREE}/include/word_source_config.hpp)
add_custom_command(OUTPUT ${WORD_SOURCE_CONFIG}
    COMMAND source_index
    WORKING_DIRECTORY ${WHITAKER_SUBTREE}
    DEPENDS source_index
        ${WHITAKER_SUBTREE}/data/source/DICTLINE.GEN ${WHITAKER_SUBTREE}/data/source/INFLECTS.LAT
        ${WHITAKER_SUBTREE}/data/source/UNIQUES.LAT ${WHITAKER_SUBTREE}/data/source/ADDONS.LAT)
add_custom_target(word_source_config DEPENDS ${WORD_SOURCE_CONFIG})
