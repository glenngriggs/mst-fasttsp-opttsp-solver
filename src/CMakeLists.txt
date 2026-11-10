# The algorithm library: no I/O beyond the stream helpers in output/svg, no command-line code.
add_library(tsp STATIC
  branch_and_bound.cpp
  generator.cpp
  held_karp.cpp
  instance.cpp
  neighbor_lists.cpp
  or_opt.cpp
  output.cpp
  pipeline.cpp
  solver_factory.cpp
  svg.cpp
  tour.cpp
  two_opt.cpp
  union_find.cpp)
add_library(tsp::tsp ALIAS tsp)

target_include_directories(tsp
  PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(tsp PUBLIC cxx_std_20)
tsp_enable_warnings(tsp)
