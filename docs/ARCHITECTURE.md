# Architecture

This document explains how the solver is put together and why. The README covers usage and
measured performance.

## Layers

```
apps/zoo.cpp                 main(): argv -> tsp::cli::run(args, cin, cout, cerr)
  |
apps/cli/ (tsp_cli)          option parsing, mode dispatch, error -> exit code, --stats, --svg
  |
SolverFactory                "insertion+2opt+oropt" / "bnb" -> std::unique_ptr<Solver>
  |
Solver (runtime strategy)    HeuristicPipeline, BranchAndBoundSolver, HeldKarpSolver
  |    TourConstructor        NearestNeighbor, CheapestInsertion, FarthestInsertion
  |    TourImprover           TwoOpt, OrOpt
  |
algorithm cores              templates over Metric: PrimMst, KruskalMst, the constructors,
  |                          closedTourLength; concrete: BranchAndBound, HeldKarp (on a
  |                          DistanceMatrix), TwoOpt, OrOpt, NeighborLists (on points)
  |
Metric (compile-time policy) EuclideanMetric, ZoneRestrictedMetric, SubsetMetric, DistanceMatrix
  |
value types                  Point, Zone, Instance, Tour, Edge, MstResult, Deadline
```

The algorithms live in the static library `tsp` (public headers in `include/tsp`, installable
with an exported `tsp::tsp` target for `find_package(tsp)`). The command-line front end is a
second library, `tsp_cli` in `apps/cli`, that links `tsp`; library consumers never pull in CLI
code, while the unit tests still exercise the real CLI in-process (`tsp::cli::run` takes streams)
and the integration tests run the real binary.

## Two kinds of polymorphism, each where it fits

**Compile time: the `Metric` concept.** Every algorithm's hot loop asks "how far is i from j?"
millions of times. A virtual call there would block inlining of a few-instruction distance
computation, so algorithms are templates constrained by

```cpp
template <typename M>
concept Metric = requires(const M& m, std::size_t i, std::size_t j) {
  { m.size() } -> std::convertible_to<std::size_t>;
  { m(i, j) } -> std::convertible_to<double>;
};
```

The templates are the code whose inner loop is the distance call and that is reused across
metrics: `PrimMst`, `KruskalMst`, the tour constructors and `closedTourLength`. Components that
only ever use one metric are concrete on purpose: branch and bound and Held-Karp always run on a
precomputed `DistanceMatrix`, and the local-search improvers and `NeighborLists` work on the
points directly with `EuclideanMetric`, because a matrix does not scale to their input sizes.

The same `PrimMst` code then serves three purposes with zero overhead:

| Metric | Used for |
| --- | --- |
| `ZoneRestrictedMetric` | the MST mode (forbidden wild-safe edges are `+inf`) |
| `EuclideanMetric` | MST lower bounds in benchmarks, heuristic construction |
| `SubsetMetric<DistanceMatrix>` | branch and bound: MST over just the unvisited vertices |

**Run time: strategy interfaces.** Which constructor and which improvers to run is a user choice
made once per process, so virtual dispatch costs nothing measurable and buys composability:
`TourConstructor`, `TourImprover` and `Solver` are small abstract classes (copy and move disabled
to prevent slicing, virtual destructor), and `SolverFactory` maps names to factories. A pipeline spec such as
`farthest+2opt+oropt` is parsed into one constructor plus a chain of improvers; adding a new
improver is one `addImprover` call. MST algorithms return a tree rather than a tour, so they
have a small table of their own in the CLI (`cli::mstAlgorithms()`: name, help text, function);
dispatch, `--help` and error messages all come from that one table, so adding an algorithm is one
row.

## Geometry and overflow

Coordinates are full-range `int32`. A coordinate difference needs 33 bits, so it is taken in
`int64`. The squared distance can need 65 bits, which no integer type holds, so each difference is
converted to `double` (exact, since |d| < 2^53) and squared there. Every square is correctly
rounded and the result is bit-exact whenever the true squared distance is below 2^53.

The original implementation computed `dx*dx + dy*dy` in `long`, which overflows for two pairs in
the `int32-extremes` test input and made its OPTTSP answer wrong (see "Behaviour changes" in the
README). The geometry tests pin the `INT32_MIN`/`INT32_MAX` corners.

## MST: why dense Prim

For n points every pair is a candidate edge, so E = n(n-1)/2.

* **Kruskal** must materialize and sort all E edges: O(n^2 log n) time, O(n^2) memory
  (800 MB at n = 10,000 even with 16-byte edge records).
* **Heap-based Prim** is O(E log V) and also touches every edge.
* **Dense Prim** (the array version) is O(n^2) time and O(n) memory, and evaluates each distance
  exactly once, on demand.

`PrimMst` stores the frontier (vertices not yet in the tree) as parallel arrays of vertex id,
best key and best parent. Each iteration is a single fused, sequential pass that relaxes every
frontier slot against the newest tree vertex and tracks the minimum; the chosen slot is removed by
swap-and-pop, so the scanned range shrinks every step. Ties are broken by lowest vertex id, which
makes the tree independent of frontier order and reproduces the original program's output byte
for byte. Disconnection (no finite key left) throws `DisconnectedGraphError`, which the CLI turns
into `Cannot construct MST`.

`KruskalMst` (with `UnionFind`: union by rank plus path compression) exists to cross-validate
Prim in tests and to quantify the difference in benchmarks: about 40x slower at n = 5,000.

## Tours

`Tour` is a value type: the vertex order plus its cached length. The only way to make one is
`Tour::fromOrder(order, metric)`, which computes the length, so the cached cost cannot disagree
with the order; `recomputeCost` refreshes it. The order is rotated so vertex 0 comes first, which
is both the output format and a canonical form for tests.
`validate(n)` checks the permutation invariant and the CLI calls it before printing.

### Construction (O(n^2) each)

* `NearestNeighbor`: greedy walk.
* `CheapestInsertion`: vertices 2, 3, ... inserted in index order at the cheapest position. This
  is the original FASTTSP. `detail::InsertionTour` caches the length of every tour edge, so
  scoring all m insertion positions costs m distance evaluations instead of 3m (the distance from
  the new vertex to `order[i]` is shared by the two edges meeting there). The arithmetic is
  identical to the naive formula, so the tours match the original exactly; it is 2x faster.
* `FarthestInsertion`: maintains each outside vertex's distance to the tour and always inserts the
  farthest one, which lays out the convex outline first.

### Local search

Both improvers share three ideas:

1. **Candidate lists.** `NeighborLists` holds the k = 10 nearest neighbours of every vertex
   (`HeuristicPipeline::kNeighborCount` is the single setting; improvers read k from the lists).
   They are built with a grid of about sqrt(n/2) columns and rows whose boundaries are quantiles
   of the x and y coordinates, so each column and row holds about the same number of points
   whatever the distribution. Rings of cells are scanned outward until the distance from the
   query point to the ring's boundary lines exceeds the k-th best distance. Equal-width cells
   would let one far outlier squeeze every other point into a single cell (O(n^2)); quantile cells
   do not. Only many points sharing one location remain O(n) per query. Moves are only tried
   towards these neighbours, turning an O(n^2) neighbourhood into O(nk).
2. **Don't-look bits.** A FIFO `WorkQueue` holds only vertices whose surroundings changed; each
   vertex is queued at most once, so a ring buffer of size n suffices.
3. **Relative gain tolerance.** A move is applied only if it shortens the tour by more than
   1e-12 of the removed length, so floating-point noise cannot make the search cycle.

`TwoOpt` keeps the tour as an array plus inverse index. A move replaces (a, b), (c, d) with
(a, c), (b, d) by reversing the path b..c; reversing the complementary path gives the same cycle,
so the shorter side is reversed (at most n/2 swaps). The neighbour scan for `a` stops as soon as
d(a, c) >= d(a, b), since no later candidate can produce a gain.

`OrOpt` moves segments of 1-3 vertices (optionally reversed) next to a near neighbour. It keeps
the tour as successor/predecessor arrays, so a move is O(1) however far the segment travels.

`HeuristicPipeline` runs the improver chain repeatedly until a whole pass changes nothing. Don't
-look bits only approximate a local optimum (a reversal can enable a move between two unchanged
edges), so that final full pass is what certifies one. Construction always completes so there is
always a tour to return; the time limit (`SolveOptions::timeLimit`) starts when it finishes, and
all improvers share the resulting `Deadline` (`steady_clock`). Starting the clock after
construction matters for large inputs: O(n^2) insertion on 50,000 points takes about 2 s, and a
budget that included it would leave local search, which needs only tens of milliseconds, no time
at all.

## Exact solvers

### Branch and bound

`BranchAndBound` replaces the original's global state (`best_path`, `best_cost`, a static
3000-element scratch array) with members. The children of a node at depth d are sorted in a
block of n - d candidates; the blocks for successive depths are packed into one vector, appended
the first time the search reaches a depth and reused afterwards, so memory follows how deep the
search actually goes instead of n^2.

* A node is a fixed prefix `path[0..depth)`; the unvisited vertices are `path[depth..n)`, and
  children are generated by swapping into position `depth` (the classic `genPerms` scheme).
* Lower bound: prefix cost + MST(unvisited) + the cheapest edge from each end of the prefix into
  the unvisited set. Any completion is a Hamiltonian path through the unvisited vertices (at least
  their MST) plus one edge back to each end.
* The incumbent is seeded by `insertion+2opt+oropt`, which is usually optimal or within a few
  percent, so pruning is effective from the root.
* Children are sorted nearest-first; once prefix + edge reaches the incumbent, all remaining
  siblings are cut off together.
* Pruning compares the bound with the incumbent exactly. Rounding can only affect nodes whose
  true bound is within rounding error of the incumbent, which changes the result by at most that
  much, far below the two-decimal output.
* Time limit: `BranchAndBoundSolver` starts the clock before seeding. If the seed already used
  the budget, the O(n^2) matrix is never built. Otherwise the search reads the clock before every
  bound evaluation; a node costs a Prim over n - depth vertices, so one clock read per node is
  noise and the search overshoots the deadline by at most one node. The CLI prints a warning when
  OPTTSP returns an unproven tour.
* `SearchStats` reports nodes expanded and pruned, the root bound (and its gap to the optimum)
  and whether the search finished or hit the deadline.
* The solver keeps a reference to the matrix; `BranchAndBound(const DistanceMatrix&&)` is deleted
  so a temporary cannot bind to it (the same goes for `HeldKarp`).

### Held-Karp

`HeldKarp` is the O(2^n n^2) bitmask DP with parent pointers for reconstruction, limited to 20
vertices (about 90 MB). Its state array is laid out `subset * m + end`, so the inner loop over
predecessors reads one contiguous row. It shares no code with branch and bound, which makes the
two a strong cross-check: the unit tests require B&B == Held-Karp == brute-force enumeration on
21 random instances with 4-10 vertices, and the integration tests run Held-Karp on every golden
input with at most 20 vertices.

## Memory layout notes

* `DistanceMatrix` is one row-major `std::vector<double>`; `row(i)` is a `std::span`, which branch
  and bound uses for its scans from a fixed vertex. Scattered lookups at n = 4,000 are 1.3x faster
  than `vector<vector<double>>` (one fewer dependent load,
  no per-row allocation). For large n even the flat matrix loses to recomputing the distance,
  because a lookup is a cache miss and a sqrt is ~20 cycles; that is why the heuristics use
  `EuclideanMetric` and only the exact solvers (small n, heavy reuse) build a matrix.
* `NeighborLists` and Kruskal's edge records use 32-bit vertex ids.
* Prim's frontier is structure-of-arrays and compacted in place.

## Error handling

Errors are exceptions inside the library and exit codes at the boundary:

| Exception | Message on stderr (exit 1) |
| --- | --- |
| `cli::UsageError` | `Error: Invalid command line option`, `Error: Invalid mode`, `Error: No mode specified`, `Error: Invalid time limit` |
| `UnknownAlgorithmError` | `Error: Unknown algorithm 'x' (see --help)`, for tour and MST algorithms alike |
| `InputError` | `Error: Invalid input: ...` (bad or malformed count, truncated input, malformed or out-of-range coordinates) |
| `DisconnectedGraphError` | `Cannot construct MST` |
| other `std::exception` | `Error: ...` (for example Held-Karp on more than 20 vertices) |

`--svg` output goes through a small RAII class: the file is opened before solving (a bad path
fails fast), written to `<path>.partial`, flushed and checked, and renamed over the target only
on success. If anything fails, the destructor removes the partial file, so an existing drawing
survives a failed run and a write error (a full disk) is reported rather than ignored.

## Testing strategy

* **Unit tests** (GoogleTest, one file per component): geometry edge cases, parsing errors,
  metric and matrix equivalence, union-find against naive labelling, Prim vs Kruskal on 80
  random instances with and without zones (including disconnected ones), kNN vs brute force on
  uniform, duplicate, collinear and extreme-coordinate inputs, constructors and improvers
  (validity, recomputed cost, monotonicity, local optimality), exact solvers vs brute force,
  factory parsing, output formatting, SVG structure, and the CLI run in-process.
* **Integration tests** (`tests/integration/run_case.py`, registered per case with CTest):
  every golden input in every mode against the original program's outputs, Kruskal and
  Held-Karp cross-checks, SVG well-formedness, and exact stderr/exit-code checks for every error.
* Both suites run under the `release` and `asan` (AddressSanitizer + UBSan +
  `_GLIBCXX_ASSERTIONS`) presets in CI.
