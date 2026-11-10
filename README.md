# MST / FASTTSP / OPTTSP Route Solver

A C++20 library and command-line tool for three related graph problems on points in the plane:

| Mode | Problem | Default algorithm |
| --- | --- | --- |
| `MST` | Minimum spanning tree where *wild* and *safe* vertices may only connect through *border* vertices | Dense Prim, O(n^2) time, O(n) memory |
| `FASTTSP` | Good travelling-salesman tour, fast | Cheapest insertion + 2-opt + Or-opt with candidate lists, under a time budget |
| `OPTTSP` | Provably optimal tour | Branch and bound with an MST lower bound, seeded by the heuristic |

The executable keeps its original name and interface (`zoo -m MODE < input`). The algorithms
live in the `tsp` static library (installable, `find_package(tsp)`); the command-line front end
is a separate `tsp_cli` library under `apps/`. Both are covered by 300 unit tests and 86
end-to-end tests.

![Tour of 200 random points](docs/tour-200.svg)

*`zoo -m FASTTSP --svg docs/tour-200.svg` on 200 uniform random points. The red marker is vertex
0, where every tour starts.*

## Features

* **Zone-constrained MST** with Prim (default) or Kruskal + union-find (`-a kruskal`). Prim's
  output is byte-identical to the original implementation on every sample; Kruskal prints the
  same tree and weight with the edges in a different order.
* **Pluggable heuristics.** Any constructor (`nn`, `insertion`, `farthest`) can be followed by
  any chain of improvers (`2opt`, `oropt`), for example `-a farthest+2opt+oropt`.
* **Two exact solvers.** Branch and bound (`bnb`) and Held-Karp dynamic programming
  (`heldkarp`, up to 20 vertices), cross-checked against each other and against brute force.
* **Anytime behaviour.** `--time-limit MS` is the budget for improving a tour. The first tour is
  always built in full; local search starts the clock after it, branch and bound before seeding,
  and both return their best valid tour when it runs out (branch and bound checks before every
  node). Huge values mean "unlimited" rather than overflowing. If OPTTSP is cut short, stderr says
  the tour is not proven optimal.
* **Instrumentation.** `--stats` prints per-stage cost and timing, plus nodes expanded, nodes
  pruned and the root lower-bound gap for exact search.
* **SVG output.** `--svg FILE` draws the tree (vertices coloured by zone) or the tour.
* **Robust input.** Full-range `int32` coordinates without overflow; clear errors for a bad
  count, truncated input, malformed or out-of-range numbers; n = 0, 1 and 2 work in every mode.

## Design highlights

The full write-up is in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). In short:

* **Compile-time policies for hot loops, run-time strategies for composition.** The MST
  algorithms (`PrimMst`, `KruskalMst`), the tour constructors and `closedTourLength` are templates
  over a C++20 `Metric` concept (`EuclideanMetric`, `ZoneRestrictedMetric`, `DistanceMatrix`,
  `SubsetMetric`), so the distance call inlines. The same `PrimMst` template computes the
  zone-restricted MST and, through a `SubsetMetric` view, the branch-and-bound lower bound. The
  exact solvers are concrete classes over `DistanceMatrix` (they always want the precomputed
  matrix), and the local-search improvers compute Euclidean distances directly. Choosing *which* algorithms to run uses small virtual interfaces (`TourConstructor`,
  `TourImprover`, `Solver`) assembled by a `SolverFactory` from names like
  `insertion+2opt+oropt`.
* **Value types and RAII throughout.** `Tour`, `Instance`, `MstResult` and `Deadline` are plain
  values, and a `Tour`'s cost is always computed from a metric, never supplied. The original's
  globals and the static 3000-element scratch array became members of a `BranchAndBound` object
  whose buffers are reused across nodes. Classes that keep a reference (`BranchAndBound`,
  `HeldKarp`) delete their rvalue constructors, so binding a temporary does not compile.
* **Cache-aware data layout.** Flat row-major `DistanceMatrix`; structure-of-arrays Prim frontier
  compacted by swap-and-pop; 32-bit ids in neighbour lists and Kruskal edge records; Held-Karp
  states laid out so the inner loop reads one contiguous row.
* **Algorithmic engineering.** Neighbour lists (kNN over a grid with quantile-based cells, so
  outliers and clusters stay fast) and don't-look bits make 2-opt and Or-opt O(nk) per pass; 2-opt reverses the shorter side of the cycle; Or-opt relinks a doubly
  linked list in O(1); cheapest insertion caches edge lengths to cut distance evaluations 3x
  while producing exactly the same tours.

## Build, test, benchmark

Requires CMake >= 3.20 and a C++20 compiler (tested with GCC 13.3). GoogleTest 1.15.2 and Google
Benchmark 1.9.1 are fetched automatically.

```sh
cmake --preset release && cmake --build --preset release -j   # build/release/zoo
ctest --preset release                                         # unit + integration tests
cmake --preset asan && cmake --build --preset asan -j && ctest --preset asan   # ASan + UBSan
./build/release/benchmarks/tsp_benchmarks --benchmark_counters_tabular=true
```

The `Makefile` wraps the same commands: `make`, `make test`, `make test-asan`, `make bench`,
`make format`, `make lint` (clang-format check plus clang-tidy, also run in CI), `make clean`.
Options: `-DTSP_BUILD_TESTS=OFF`, `-DTSP_BUILD_BENCHMARKS=OFF`. `cmake --install build/release
--prefix DIR` installs `zoo`, `libtsp.a`, the headers and a `tspConfig.cmake` for
`find_package(tsp)` (target `tsp::tsp`).

```
include/tsp/        public headers of the tsp library (one per component)
src/                library implementation
apps/cli/           tsp_cli library: option parsing, mode dispatch, --stats, --svg
apps/zoo.cpp        main(): forwards argv and the standard streams to tsp::cli::run
tests/unit/         GoogleTest, one file per component
tests/integration/  run_case.py + data/ (golden inputs and expected outputs)
benchmarks/         Google Benchmark suite; data/ holds the end-to-end OPTTSP inputs
docs/               ARCHITECTURE.md and figures
```

## CLI usage

Input on stdin: a vertex count N, then N lines `x y` (32-bit integers).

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

MST output is the total weight, then one edge `u v` (u < v) per line. Tour output is the length,
then the vertex order starting at 0. All costs have two decimals.

`--stats` writes a report to stderr:

```
$ ./build/release/zoo -m OPTTSP -s < tests/integration/data/sample-c.in > /dev/null
algorithm         bnb
vertices          30
cost              457.83
wall time         46.728 ms
stage             seed insertion: cost 475.66, 0.003 ms
stage             seed neighbor lists: cost 475.66, 0.017 ms
stage             seed 2opt pass 1: cost 467.69, 0.002 ms
stage             seed oropt pass 1: cost 467.69, 0.002 ms
stage             seed 2opt pass 2: cost 467.69, 0.001 ms
stage             seed oropt pass 2: cost 467.69, 0.001 ms
stage             distance matrix: cost 467.69, 0.002 ms
stage             branch and bound: cost 457.83, 46.695 ms
nodes expanded    5218
nodes pruned      84765
root lower bound  416.56 (gap 9.02%)
proven optimal    yes
```

More examples:

```sh
zoo -m FASTTSP -a nn+2opt+oropt < points.txt          # different construction
zoo -m FASTTSP --time-limit 200 < points.txt          # 200 ms for local search
zoo -m OPTTSP -a heldkarp < small.txt                 # dynamic programming, n <= 20
zoo -m MST -a kruskal --svg tree.svg < points.txt     # Kruskal, plus a drawing
zoo --help                                            # every option and algorithm
```

| Option | Meaning |
| --- | --- |
| `-m, --mode MST\|FASTTSP\|OPTTSP` | required |
| `-a, --algorithm NAME` | `prim`, `kruskal` (MST); `bnb`, `heldkarp`, or `CONSTRUCTOR[+IMPROVER...]` (tours) |
| `-s, --stats` | algorithm, size, cost, wall time, per-stage timings, search counters on stderr |
| `-t, --time-limit MS` | budget for improving the tour (default 1000 ms for FASTTSP, unlimited otherwise; ignored by MST) |
| `--svg FILE` | write an SVG drawing |
| `-h, --help` | usage |

Options are parsed like `getopt_long`: short options can be clustered (`-sm MST`), long options
can be abbreviated to a unique prefix (`--mod MST`), and `--` ends the options.

Errors go to stderr with exit code 1: `Error: Invalid command line option`, `Error: Invalid mode`,
`Error: No mode specified`, `Cannot construct MST`, `Error: Invalid input: ...`,
`Error: Unknown algorithm '...'`. A failed run never leaves a partial `--svg` file behind: the
drawing is written beside the target and renamed into place only once it is complete.

![Zone-constrained MST](docs/mst-zones-200.svg)

*`zoo -m MST --svg`: wild vertices (orange, x < 0 and y < 0) reach the safe region (green) only
through border vertices (blue, on the negative axes).*

## Performance

All numbers were measured on this repository's development machine: 32-core x86-64 at
2.4 GHz (WSL2), GCC 13.3, `release` preset (`-O3`), single-threaded. Other jobs were running at the
time (load average about 2), so treat differences under ~10% as noise.

### End to end versus the original implementation

Best of five runs of the whole process (parse, solve, print), timed with `/usr/bin/time`.

| Workload | Original | This version | Result |
| --- | ---: | ---: | --- |
| MST, 10,000 points (`sample-ab`) | 0.36 s | 0.14 s | identical output |
| FASTTSP, 10,000 points | 0.17 s | 0.08 s | tour 5.8% shorter |
| OPTTSP, 30 points (`sample-c`) | 0.08 s | 0.04 s | same optimum |
| OPTTSP, `benchmarks/data/random-30-2.in` | 0.05 s | 0.02 s | same optimum |
| OPTTSP, `benchmarks/data/random-30-1.in` | 0.57 s | 0.33 s | same optimum |
| OPTTSP, `benchmarks/data/random-30-3.in` | 31.7 s | 17.6 s | same optimum |
| OPTTSP, `benchmarks/data/random-35-1.in` | 4.14 s | 2.19 s | same optimum |
| OPTTSP, `benchmarks/data/random-35-2.in` | 29.8 s | 13.6 s | same optimum |

The OPTTSP rows are single runs; exact-search time varies enormously between instances of the
same size (30 points: 0.02 s to 17.6 s above), so the stable result is the roughly 2x speedup
over the original on the same input, not an absolute size limit.

FASTTSP cost on the samples (lower is better): `ab` 8185998.29 -> 7709862.13, `c`/`d`
475.66 -> 467.69, `e`/`f` 336.74 -> 330.16.

### Google Benchmark highlights

MST, uniform random points:

| n | Prim | Kruskal | Prim, zone-restricted |
| ---: | ---: | ---: | ---: |
| 1,000 | 1.4 ms | 30 ms | 1.5 ms |
| 5,000 | 24 ms | 1,001 ms | 31 ms |
| 10,000 | 89 ms | 4,269 ms | 128 ms |

Tour heuristics, run to a local optimum with no time limit. "Over MST" is how far the tour
length is above the MST weight. The MST is a lower bound on the optimal tour, so this measures
quality without needing the optimum (even an optimal tour scores well above 0%):

| Algorithm | n = 1,000 | n = 10,000 | over MST (n = 10,000) |
| --- | ---: | ---: | ---: |
| `nn` | 0.6 ms | 59 ms | 36.1% |
| `insertion` (original FASTTSP) | 0.8 ms | 70 ms | 25.9% |
| `farthest` | 2.4 ms | 274 ms | 24.1% |
| `insertion+2opt` | 1.6 ms | 81 ms | 22.9% |
| `insertion+2opt+oropt` (default) | 1.9 ms | 86 ms | 18.7% |
| `nn+2opt+oropt` | 1.6 ms | 72 ms | 15.9% |
| `farthest+2opt+oropt` | 3.4 ms | 284 ms | 18.6% |

`insertion` stays the FASTTSP default because it starts from exactly the original tour, so the
result can never be worse than the original program's; `nn+2opt+oropt` is faster and better on
uniform inputs and is one flag away.

Building the neighbour lists for 10,000 points takes 6.9 ms on the uniform instance and 7.0 ms
when the same number of points is squeezed into a 1,000-unit square plus one outlier at the
`int32` corner. The grid's cells are coordinate quantiles; with equal-width cells (the previous
version) the outlier put almost every point in one cell, and a 20,000-point instance of that
shape took 652 ms instead of 14 ms. The remaining worst case is many identical points (no grid
can separate them): 20,000 copies of one point take about 0.6 s.

Exact solvers (search only, seeded with the heuristic tour):

| n | Branch and bound | nodes expanded / pruned | Held-Karp | DP states |
| ---: | ---: | ---: | ---: | ---: |
| 10 | 0.17 ms | 853 / 3,332 | 0.05 ms | 2,295 |
| 12 | 0.02 ms | 59 / 382 | 0.33 ms | 11,253 |
| 14 | 0.48 ms | 376 / 2,941 | 1.8 ms | 53,235 |
| 16 | 0.47 ms | 327 / 2,690 | 9.1 ms | 245,745 |

Held-Karp grows as 2^n n^2 regardless of the instance. Branch and bound depends on how tight the
bound is on the particular instance: it usually reaches further than Held-Karp's 20-vertex memory
limit, but with no guarantee (the 30-point inputs above range from 0.02 s to 17.6 s).

Distance storage, 1M scattered lookups at n = 4,000 (128 MB of distances): flat `DistanceMatrix`
5.3 ms, `vector<vector<double>>` 7.1 ms, recomputing with `EuclideanMetric` 1.2 ms. Sequential
row sweeps differ by about 15% (8.1 ms vs 9.3 ms). Recomputing wins once the matrix outgrows the cache,
which is why the heuristics never build one.

## Behaviour changes from the original

* **OPTTSP is now correct for extreme coordinates.** The original computed `dx*dx + dy*dy` in a
  64-bit integer, which overflows for two pairs of points in `int32-extremes` (formerly
  `test-3-MST.txt`), and reported 6074005737.96. Both new exact solvers, and an exact-arithmetic
  Python enumeration, give 6074003882.77; the golden file holds the corrected value.
* **FASTTSP tours are shorter.** The original insertion tour is now followed by 2-opt and Or-opt
  (with a 1 s default budget that starts after construction, so even inputs whose construction
  alone takes over a second still get improved), so the printed tour differs but is never
  longer.
* **OPTTSP can be time-limited.** With `--time-limit`, an interrupted search prints its best tour
  as usual (exit code 0) plus `Warning: time limit reached; the tour is not proven optimal` on
  stderr.
* **Small inputs work.** n = 0 crashed every mode, n = 1 crashed OPTTSP and made FASTTSP print a
  two-vertex tour; all modes now print a valid result (`0.00` and an empty or single-vertex
  tour).
* **Missing mode** now prints `Error: No mode specified` (the original printed
  `Error: Invalid mode`). Invalid options no longer print getopt's extra diagnostic line, and
  stray positional arguments are rejected instead of ignored.
* **Malformed input** is reported (`Error: Invalid input: ...`, exit 1) instead of being read as
  zeros.
