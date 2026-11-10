find_package(Python3 COMPONENTS Interpreter)
if(NOT Python3_Interpreter_FOUND)
  message(WARNING "Python 3 not found: integration tests are disabled")
  return()
endif()

set(TSP_RUNNER ${CMAKE_CURRENT_SOURCE_DIR}/run_case.py)
set(TSP_DATA ${CMAKE_CURRENT_SOURCE_DIR}/data)
set(TSP_ZOO $<TARGET_FILE:zoo>)

# Golden tests: every data/<case>.in with a data/<case>.<MODE>.expected file.
file(GLOB TSP_GOLDEN_INPUTS CONFIGURE_DEPENDS ${TSP_DATA}/*.in)
foreach(input IN LISTS TSP_GOLDEN_INPUTS)
  get_filename_component(case ${input} NAME_WE)
  file(STRINGS ${input} header LIMIT_COUNT 1)
  string(STRIP "${header}" vertex_count)

  foreach(mode MST FASTTSP OPTTSP)
    set(expected ${TSP_DATA}/${case}.${mode}.expected)
    if(NOT EXISTS ${expected})
      continue()
    endif()
    add_test(NAME golden.${case}.${mode}
      COMMAND ${Python3_EXECUTABLE} ${TSP_RUNNER} golden --zoo ${TSP_ZOO}
              --input ${input} --mode ${mode} --expected ${expected})

    # Cross-validate with the independent implementations. Kruskal materializes all n^2/2 edges
    # and Held-Karp is exponential, so both are limited to small inputs.
    if(mode STREQUAL "MST" AND vertex_count LESS_EQUAL 2000)
      add_test(NAME golden.${case}.MST.kruskal
        COMMAND ${Python3_EXECUTABLE} ${TSP_RUNNER} golden --zoo ${TSP_ZOO}
                --input ${input} --mode MST --expected ${expected} --algorithm kruskal)
    elseif(mode STREQUAL "OPTTSP" AND vertex_count LESS_EQUAL 20)
      add_test(NAME golden.${case}.OPTTSP.heldkarp
        COMMAND ${Python3_EXECUTABLE} ${TSP_RUNNER} golden --zoo ${TSP_ZOO}
                --input ${input} --mode OPTTSP --expected ${expected} --algorithm heldkarp)
    endif()
  endforeach()
endforeach()

# SVG output is well-formed and complete.
foreach(mode MST FASTTSP)
  add_test(NAME svg.sample-c.${mode}
    COMMAND ${Python3_EXECUTABLE} ${TSP_RUNNER} svg --zoo ${TSP_ZOO}
            --input ${TSP_DATA}/sample-c.in --mode ${mode})
endforeach()

# Error handling: exact stderr line and exit code 1.
function(tsp_add_error_test name message input)
  set(input_args "")
  if(input)
    set(input_args --input ${input})
  endif()
  add_test(NAME error.${name}
    COMMAND ${Python3_EXECUTABLE} ${TSP_RUNNER} error --zoo ${TSP_ZOO} ${input_args}
            --stderr ${message} -- ${ARGN})
endfunction()

set(TSP_ERRORS ${TSP_DATA}/errors)
tsp_add_error_test(invalid-mode "Error: Invalid mode" ${TSP_DATA}/spec-example.in -m TSP)
tsp_add_error_test(lowercase-mode "Error: Invalid mode" ${TSP_DATA}/spec-example.in --mode mst)
tsp_add_error_test(no-mode "Error: No mode specified" ${TSP_DATA}/spec-example.in)
tsp_add_error_test(no-mode-with-stats "Error: No mode specified" ${TSP_DATA}/spec-example.in -s)
tsp_add_error_test(invalid-flag "Error: Invalid command line option" ${TSP_DATA}/spec-example.in
                   -m MST -x)
tsp_add_error_test(missing-mode-value "Error: Invalid command line option"
                   ${TSP_DATA}/spec-example.in -m)
tsp_add_error_test(disconnected-mst "Cannot construct MST" ${TSP_ERRORS}/disconnected.in -m MST)
tsp_add_error_test(truncated-input
                   "Error: Invalid input: expected 4 vertices but input ended after 2"
                   ${TSP_ERRORS}/truncated.in -m FASTTSP)
tsp_add_error_test(negative-count
                   "Error: Invalid input: vertex count must be non-negative, got -5"
                   ${TSP_ERRORS}/negative-count.in -m OPTTSP)
tsp_add_error_test(malformed-count "Error: Invalid input: malformed vertex count"
                   ${TSP_ERRORS}/malformed-count.in -m MST)
tsp_add_error_test(malformed-coordinates "Error: Invalid input: malformed coordinates for vertex 1"
                   ${TSP_ERRORS}/malformed.in -m MST)
tsp_add_error_test(unknown-algorithm "Error: Unknown algorithm 'insertion+3opt' (see --help)"
                   ${TSP_DATA}/spec-example.in -m FASTTSP -a insertion+3opt)
tsp_add_error_test(heldkarp-too-large "Error: Held-Karp supports at most 20 vertices, got 30"
                   ${TSP_DATA}/sample-c.in -m OPTTSP -a heldkarp)
tsp_add_error_test(invalid-time-limit "Error: Invalid time limit" ${TSP_DATA}/spec-example.in
                   -m FASTTSP --time-limit 0)
