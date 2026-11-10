# Command-line front end: option parsing, mode dispatch, --stats and --svg. A library of its own
# so the unit tests can drive the real CLI in-process; consumers of tsp never link it.
add_library(tsp_cli STATIC
  cli/app.cpp
  cli/cli.cpp)
add_library(tsp::cli ALIAS tsp_cli)
target_include_directories(tsp_cli PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tsp_cli PUBLIC tsp::tsp)
tsp_enable_warnings(tsp_cli)

add_executable(zoo zoo.cpp)
target_link_libraries(zoo PRIVATE tsp::cli)
tsp_enable_warnings(zoo)

# Keep the binary at the top of the build tree (build/<preset>/zoo), like the original Makefile.
set_target_properties(zoo PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
