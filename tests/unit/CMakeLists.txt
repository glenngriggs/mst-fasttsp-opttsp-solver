add_executable(tsp_unit_tests
  branch_and_bound_test.cpp
  cli_test.cpp
  constructors_test.cpp
  distance_matrix_test.cpp
  generator_test.cpp
  geometry_test.cpp
  held_karp_test.cpp
  improvers_test.cpp
  instance_test.cpp
  metric_test.cpp
  mst_test.cpp
  neighbor_lists_test.cpp
  output_test.cpp
  pipeline_test.cpp
  solver_factory_test.cpp
  svg_test.cpp
  timing_test.cpp
  tour_test.cpp
  union_find_test.cpp)
target_link_libraries(tsp_unit_tests PRIVATE tsp::cli GTest::gtest_main)
tsp_enable_warnings(tsp_unit_tests)

gtest_discover_tests(tsp_unit_tests
  TEST_PREFIX "unit."
  DISCOVERY_TIMEOUT 60)
