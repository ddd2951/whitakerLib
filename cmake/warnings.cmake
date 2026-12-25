# INFO: WHITAKER_WARNINGS, for the compiler in use. AppleClang gets none.
set(WHITAKER_WARNINGS
    -Wall -Wextra -Wpedantic
    -Wshadow -Wcast-align -Wcast-qual -Wdouble-promotion -Wfloat-equal
    -Wformat=2 -Wnull-dereference -Wredundant-decls -Wundef
    -Wunused-macros -Wmissing-declarations
    -Wconversion -Wsign-conversion
    -Wold-style-cast -Wnon-virtual-dtor -Woverloaded-virtual -Wsuggest-override
    -Wextra-semi -Wzero-as-null-pointer-constant)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    list(APPEND WHITAKER_WARNINGS
        -Wduplicated-cond -Wduplicated-branches -Wlogical-op
        -Wimplicit-fallthrough=5 -Wunused-const-variable=2 -Warith-conversion -Wuseless-cast)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    list(APPEND WHITAKER_WARNINGS -Wimplicit-fallthrough -Wunused-const-variable)
else()
    set(WHITAKER_WARNINGS "")
endif()
if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    # NOTE: clang-cl reads -Wall as /Wall unless it is passed to Clang explicitly.
    list(TRANSFORM WHITAKER_WARNINGS REPLACE "^-Wall$" "/clang:-Wall")
endif()
