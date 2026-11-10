# mst-fasttsp-opttsp-solver

C++20 solver for three related routing problems on points in a 2D plane: a constrained minimum spanning tree (MST), a fast approximate traveling salesman tour (FASTTSP), and an exact optimal tour (OPTTSP).

![FASTTSP tour of 200 random points](docs/tour-200.svg)

## Overview

The solver includes:

- **MST** that:
  - Splits points into safe, wild, and border zones based on their coordinates
  - Only lets wild and safe points connect through border points
  - Uses Prim's algorithm (O(n²) time, O(n) memory, a good fit for a complete graph)
  - Has Kruskal + union-find as a second implementation to cross-check Prim

- **FASTTSP** that:
  - Builds a starting tour with cheapest insertion (nearest neighbor and farthest insertion are also available)
  - Improves it with 2-opt and Or-opt local search using nearest-neighbor lists
  - Stops when it hits a time budget (1 second by default)

- **OPTTSP** that:
  - Uses branch and bound with an MST lower bound to prune partial tours
  - Starts from the FASTTSP tour so it can prune early
  - Has Held-Karp dynamic programming (up to 20 points) as a second exact solver

Distance functions are templates constrained by a C++20 concept, so the same Prim code is used for both the zone MST and the branch and bound lower bound. The tour algorithms implement small interfaces (`TourConstructor`, `TourImprover`, `Solver`) and are created by name from the command line, e.g. `-a nn+2opt+oropt`.

More detail on the design is in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Project Structure

```
.
├── apps/
│   ├── zoo.cpp                # Entry point for the zoo executable
│   └── cli/                   # Option parsing, mode dispatch, --stats and --svg output
├── include/tsp/               # Public headers
│   ├── geometry.hpp           # Points, zones, distance
│   ├── metric.hpp             # Metric concept + Euclidean and zone-restricted metrics
│   ├── distance_matrix.hpp    # Flat precomputed distance matrix
│   ├── mst.hpp                # Prim and Kruskal
│   ├── union_find.hpp
│   ├── constructors.hpp       # Nearest neighbor, cheapest insertion, farthest insertion
│   ├── improvers.hpp          # 2-opt and Or-opt
│   ├── branch_and_bound.hpp   # Exact solver
│   ├── held_karp.hpp          # Exact solver (DP)
│   ├── solver_factory.hpp     # Builds solvers from names like "insertion+2opt"
│   └── ...
├── src/                       # Library implementation
├── tests/
│   ├── unit/                  # GoogleTest unit tests, one file per component
│   └── integration/
│       ├── run_case.py        # Runs zoo on an input and checks the output
│       └── data/              # Sample inputs and expected outputs for each mode
├── benchmarks/                # Google Benchmark suite + OPTTSP benchmark inputs
├── docs/                      # ARCHITECTURE.md and SVG drawings
├── CMakeLists.txt
├── CMakePresets.json
└── Makefile
```

## Building

Requires CMake 3.20+ and a C++20 compiler (tested with g++ 13). GoogleTest and Google Benchmark are downloaded by CMake the first time you build.

```bash
make              # release build, binary ends up in build/release/zoo
make test-asan    # build and test with AddressSanitizer + UBSan
make clean
```

## Usage

Input is read from standard input: the number of points N, then N lines of `x y` integer coordinates.

```bash
./build/release/zoo -m MST < points.txt
./build/release/zoo -m FASTTSP < points.txt
./build/release/zoo -m OPTTSP < points.txt
```

Example:

```
$ cat tests/integration/data/spec-example.in
5
6 1
2 3
-5 -4
-1 6
0 -1
$ ./build/release/zoo -m MST < tests/integration/data/spec-example.in
19.02
0 1
2 4
1 3
1 4
$ ./build/release/zoo -m OPTTSP < tests/integration/data/spec-example.in
31.64
0 4 2 3 1
```

MST prints the total weight and then one edge per line. FASTTSP and OPTTSP print the tour length and then the order of the points, starting at 0.

### Options

```
-m, --mode MODE         MST, FASTTSP or OPTTSP (required)
-a, --algorithm NAME    run a different algorithm than the mode's default
-s, --stats             print timing, cost, and search stats to stderr
-t, --time-limit MS     time budget for improving the tour
    --svg FILE          save a drawing of the tree or tour
-h, --help              show all options and algorithm names
```

A few examples:

```bash
zoo -m FASTTSP -a nn+2opt+oropt < points.txt       # different starting tour
zoo -m FASTTSP --time-limit 200 < points.txt       # 200 ms for local search
zoo -m OPTTSP -a heldkarp < small.txt              # dynamic programming instead of branch and bound
zoo -m OPTTSP -s < points.txt                      # shows nodes expanded/pruned and lower bound gap
zoo -m MST --svg tree.svg < points.txt             # draws the MST colored by zone
```

## Running Tests

```bash
make test
```

- `tests/unit` has unit tests for each part of the solver (geometry, metrics, MST, union-find, tour building, local search, exact solvers, CLI parsing, etc.)
- `tests/integration` runs `zoo` on the sample inputs and checks:
  - MST weight and edges match the expected output exactly
  - OPTTSP finds the optimal cost
  - FASTTSP returns a valid tour that is never longer than the original version's
  - Bad input and bad options give the right error and exit code
- Branch and bound, Held-Karp, and brute force are checked against each other on random inputs

All tests also pass under AddressSanitizer and UBSan (`make test-asan`). CI runs both builds on every push.

## Performance

Compared against the original single-file version on the same inputs (release build):

| Workload | Original | Now |
|---|---|---|
| MST, 10,000 points | 0.36 s | 0.14 s (same output) |
| FASTTSP, 10,000 points | 0.17 s | 0.08 s (tour 5.8% shorter) |
| OPTTSP, 35 points (`benchmarks/data/random-35-2.in`) | 29.8 s | 13.6 s (same optimum) |

Run `make bench` for the full benchmark suite (Prim vs Kruskal, each heuristic's tour quality, branch and bound vs Held-Karp).

## References

- Croes, *A Method for Solving Traveling-Salesman Problems*, Operations Research, 1958 (2-opt)
- Held & Karp, *A Dynamic Programming Approach to Sequencing Problems*, Journal of the Society for Industrial and Applied Mathematics, 1962
- Little, Murty, Sweeney & Karel, *An Algorithm for the Traveling Salesman Problem*, Operations Research, 1963 (branch and bound)
