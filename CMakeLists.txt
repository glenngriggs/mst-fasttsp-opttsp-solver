cmake_minimum_required(VERSION 3.20)

project(tsp_solver
  VERSION 2.0.0
  DESCRIPTION "Zone-constrained MST, heuristic TSP and exact TSP solvers"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(TSP_BUILD_TESTS "Build unit and integration tests" ON)
option(TSP_BUILD_BENCHMARKS "Build the Google Benchmark suite" ON)

include(GNUInstallDirs)
include(cmake/CompilerWarnings.cmake)

add_subdirectory(src)
add_subdirectory(apps)

# `cmake --install` provides the zoo binary plus the library for find_package(tsp):
# target tsp::tsp with its public headers under include/tsp.
install(TARGETS zoo RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS tsp EXPORT tspTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/tsp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT tspTargets
  NAMESPACE tsp::
  FILE tspConfig.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/tsp)

if(TSP_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(TSP_BUILD_BENCHMARKS)
  add_subdirectory(benchmarks)
endif()
