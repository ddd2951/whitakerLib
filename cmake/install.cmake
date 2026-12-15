file(RELATIVE_PATH WHITAKER_PC_PREFIX "${CMAKE_INSTALL_FULL_LIBDIR}/pkgconfig" "${CMAKE_INSTALL_PREFIX}")
string(REGEX REPLACE "/$" "" WHITAKER_PC_PREFIX "${WHITAKER_PC_PREFIX}")
foreach(dir LIBDIR INCLUDEDIR)
    if(IS_ABSOLUTE "${CMAKE_INSTALL_${dir}}")
        set(WHITAKER_PC_${dir} "${CMAKE_INSTALL_${dir}}")
    else()
        set(WHITAKER_PC_${dir} "\${prefix}/${CMAKE_INSTALL_${dir}}")
    endif()
endforeach()
configure_file(whitaker.pc.in whitaker.pc @ONLY)

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/WhitakerConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(TARGETS whitaker EXPORT WhitakerTargets)
install(FILES
    include/dictionary_form_capacity.hpp
    include/latin_describe.hpp
    include/latin_generated.hpp
    include/latin_types.hpp
    include/whitaker.hpp
    include/word_source_config.hpp
    bindings/c/whitaker.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/whitaker.pc DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
# NOTE: The EUPL requires its text with every copy. Whitaker's notice covers the data.
install(FILES LICENSE data/source/LICENCE.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/whitaker)
install(EXPORT WhitakerTargets
    FILE WhitakerConfig.cmake
    NAMESPACE Whitaker::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Whitaker
)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/WhitakerConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Whitaker)
