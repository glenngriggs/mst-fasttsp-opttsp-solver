# A separate library so the unit tests can drive the CLI in-process.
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

# Put the binary at build/<preset>/zoo.
set_target_properties(zoo PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
