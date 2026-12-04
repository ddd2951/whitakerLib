# INFO: Cross-build with -DCMAKE_TOOLCHAIN_FILE=cmake/windows-x64.cmake
#  -DXWIN_SYSROOT=/path/to/xwin/splat. Put LLVM on PATH or set -DLLVM_BIN_DIR=/path/to/llvm/bin
#  and, if needed, -DCMAKE_LINKER=/path/to/lld-link.

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(XWIN_SYSROOT "" CACHE PATH "xwin sysroot containing crt and sdk")
set(LLVM_BIN_DIR "" CACHE PATH "Directory containing the LLVM tools")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES XWIN_SYSROOT LLVM_BIN_DIR CMAKE_LINKER)
if(NOT IS_DIRECTORY "${XWIN_SYSROOT}/crt/include" OR NOT IS_DIRECTORY "${XWIN_SYSROOT}/sdk/include")
    message(FATAL_ERROR "XWIN_SYSROOT must point to an xwin sysroot containing crt and sdk")
endif()

find_program(CMAKE_C_COMPILER clang-cl HINTS "${LLVM_BIN_DIR}" REQUIRED)
set(CMAKE_CXX_COMPILER "${CMAKE_C_COMPILER}")
set(CMAKE_C_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-windows-msvc)
find_program(CMAKE_AR llvm-lib HINTS "${LLVM_BIN_DIR}" REQUIRED)
find_program(CMAKE_RC_COMPILER llvm-rc HINTS "${LLVM_BIN_DIR}" REQUIRED)
find_program(CMAKE_MT llvm-mt HINTS "${LLVM_BIN_DIR}" REQUIRED)
find_program(CMAKE_LINKER lld-link HINTS "${LLVM_BIN_DIR}" REQUIRED)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "")

set(include_flags "/Zc:__cplusplus /utf-8 /imsvc\"${XWIN_SYSROOT}/crt/include\"")
foreach(directory ucrt shared um winrt cppwinrt)
    string(APPEND include_flags " /imsvc\"${XWIN_SYSROOT}/sdk/include/${directory}\"")
endforeach()
set(CMAKE_C_FLAGS_INIT "${include_flags}")
set(CMAKE_CXX_FLAGS_INIT "${include_flags}")

set(link_flags "")
foreach(directory crt/lib sdk/lib/um sdk/lib/ucrt)
    string(APPEND link_flags " /libpath:\"${XWIN_SYSROOT}/${directory}/x86_64\"")
endforeach()
set(CMAKE_EXE_LINKER_FLAGS_INIT "${link_flags}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${link_flags}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${link_flags}")
