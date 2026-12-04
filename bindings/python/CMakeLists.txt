# INFO: The whitakerlib Python module.
#  - configure: cmake -S . -B build-python -DCMAKE_BUILD_TYPE=Release -DWHITAKER_BUILD_PYTHON=ON \
#      -Dpybind11_DIR=$(python3 -m pybind11 --cmakedir)
#  - build into build-python: cmake --build build-python --target whitaker_python
find_package(pybind11 CONFIG REQUIRED)
pybind11_add_module(whitaker_python module.cpp)
target_link_libraries(whitaker_python PRIVATE whitaker)
target_compile_features(whitaker_python PRIVATE cxx_std_23)
set_target_properties(whitaker_python PROPERTIES OUTPUT_NAME whitakerlib)

if(SKBUILD)
    install(TARGETS whitaker_python LIBRARY DESTINATION . RUNTIME DESTINATION .)
    if(WIN32)
        install(FILES "$<TARGET_FILE:whitaker>" DESTINATION .)
    else()
        if(APPLE)
            set_target_properties(whitaker_python PROPERTIES INSTALL_RPATH "@loader_path")
        else()
            set_target_properties(whitaker_python PROPERTIES INSTALL_RPATH "$ORIGIN")
        endif()
        # NOTE: Wheels need the actual library file under its loader name, without symlinks.
        install(FILES "$<TARGET_FILE:whitaker>" DESTINATION . RENAME "$<TARGET_SONAME_FILE_NAME:whitaker>")
    endif()
endif()
