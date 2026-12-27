# NOTE: Its own src is searched before that of the library's gen. So no file here may have the name of one there, except
#  main.cpp and steps.hpp, which is meant to take the place of the library's.
file(GLOB SAGER_STEPS CONFIGURE_DEPENDS src/execution_steps/*.cpp)
add_executable(gen_sager src/main.cpp ${SAGER_STEPS})
target_include_directories(gen_sager PRIVATE src)
target_link_libraries(gen_sager PRIVATE gen_reflection gen_support)
add_custom_target(write_sager COMMAND gen_sager WORKING_DIRECTORY ${WHITAKER_SUBTREE} USES_TERMINAL)
add_dependencies(gen gen_sager)
