# Architecture

Notes on how the solver is put together and why some of the main decisions were made.

## Layers

```
apps/zoo.cpp          main(), passes argv and the streams to tsp::cli::run
apps/cli/             option parsing, picking the mode, --stats, --svg
SolverFactory         turns a name like "insertion+2opt+oropt" into a Solver
Solver                HeuristicPipeline, BranchAndBoundSolver, HeldKarpSolver
  TourConstructor     NearestNeighbor, CheapestInsertion, FarthestInsertion
  TourImprover        TwoOpt, OrOpt
algorithms            PrimMst, KruskalMst, BranchAndBound, HeldKarp, NeighborLists
Metric                EuclideanMetric, ZoneRestrictedMetric, SubsetMetric, DistanceMatrix
value types           Point, Zone, Instance, Tour, Edge, MstResult, Deadline
```

The algorithms are in a static library, `tsp`, and the command line code is in a separate library, `tsp_cli`. That way anything using the algorithms doesn't pull in the CLI. `tsp::cli::run` takes streams instead of using `std::cin`/`std::cout` directly, so the unit tests can run the real CLI without starting a process.

## Templates vs Virtual Functions

The project uses both, for different reasons.

**Templates for distance functions.** Every algorithm's inner loop asks for the distance between two points, often millions of times. A virtual call there would prevent the compiler from inlining a calculation that's only a few instructions, so the algorithms are templates constrained by a C++20 concept:

```cpp
template <typename M>
concept Metric = requires(const M& m, std::size_t i, std::size_t j) {
  { m.size() } -> std::convertible_to<std::size_t>;
  { m(i, j) } -> std::convertible_to<double>;
};
```

This lets the same `PrimMst` code be used in three places:

| Metric | Used for |
|---|---|
| `ZoneRestrictedMetric` | MST mode (edges between wild and safe points are infinite) |
| `EuclideanMetric` | Plain MST, used as a lower bound in benchmarks |
| `SubsetMetric<DistanceMatrix>` | Branch and bound, MST over only the unvisited points |

Not everything is a template. Branch and bound and Held-Karp always use a precomputed `DistanceMatrix`, and the local search code always works on the raw points, so those are normal classes.

**Virtual functions for choosing algorithms.** Which algorithms to run is picked once per program run, so a virtual call costs nothing noticeable there. `TourConstructor`, `TourImprover`, and `Solver` are small abstract classes (copying is disabled so they can't be sliced), and `SolverFactory` maps names to them. Adding a new improver is one `addImprover` call.

## Overflow

Coordinates can be anywhere in the `int32` range. The difference between two coordinates needs 33 bits, so it's computed as `int64`. The squared distance can need 65 bits, which doesn't fit in any integer type, so each difference is converted to `double` before squaring.

The original version computed `dx*dx + dy*dy` in a 64-bit integer, which overflowed on the `int32-extremes` test input and gave the wrong OPTTSP answer. The geometry unit tests now cover the `INT32_MIN`/`INT32_MAX` corners.

## MST

With n points every pair is a possible edge, so there are about n²/2 edges.

- Kruskal has to build and sort all of them, O(n² log n) time and O(n²) memory (around 800 MB at 10,000 points)
- Prim with a heap is O(E log V) and also looks at every edge
- Prim with a plain array is O(n²) time and O(n) memory, and computes each distance only once when it needs it

So `PrimMst` uses the array version. The points not yet in the tree are stored as parallel arrays (id, best distance, parent), and each step is one pass over them that updates distances and finds the minimum at the same time. The chosen point is removed by swapping it with the last one, so the array gets shorter every step. Ties go to the lowest id, which makes the output match the original version exactly. If the graph is disconnected it throws `DisconnectedGraphError`, which the CLI prints as `Cannot construct MST`.

`KruskalMst` (with a `UnionFind` class using union by rank and path compression) is there to check Prim's results in the tests and to compare speed in the benchmarks. It's about 40x slower at 5,000 points.

## Tours

`Tour` holds the order of the points and its total length. The only way to create one is `Tour::fromOrder(order, metric)`, which computes the length itself, so the stored length can never be out of sync with the order. The order is always rotated to start at point 0.

### Building a Tour

- `NearestNeighbor`: always go to the closest unvisited point
- `CheapestInsertion`: insert points in index order, each at the position that adds the least length. This is the original FASTTSP algorithm. It now caches the length of every tour edge, which makes it about 2x faster and still gives exactly the same tours as before.
- `FarthestInsertion`: always insert the point that's farthest from the current tour, which builds the outline first

### Improving a Tour

Both improvers use the same three ideas:

1. **Neighbor lists.** Each point keeps its 10 nearest neighbors, and moves are only tried with those neighbors. This turns an O(n²) search into O(nk). The lists are built with a grid whose cell boundaries are based on coordinate quantiles instead of equal widths, so one far away outlier can't squash every other point into a single cell.
2. **Don't-look bits.** A queue only holds points whose neighborhood changed recently, so the search skips points that can't improve.
3. **Gain tolerance.** A move is only made if it shortens the tour by more than a tiny relative amount, so floating point noise can't make the search loop forever.

`TwoOpt` replaces two edges (a, b) and (c, d) with (a, c) and (b, d), which means reversing the path between them. Reversing either side gives the same tour, so it always reverses the shorter side.

`OrOpt` moves a segment of 1 to 3 points (possibly reversed) next to one of its neighbors. The tour is stored as next/previous arrays, so a move is O(1) no matter how far the segment moves.

`HeuristicPipeline` runs the improvers over and over until a full pass changes nothing. The time limit starts after the first tour is built. Building the starting tour for 50,000 points takes about 2 seconds, so if the time limit included that, local search would never get to run.

## Exact Solvers

### Branch and Bound

`BranchAndBound` is a class that holds what used to be global variables in the original version (best path, best cost, and a fixed size scratch array).

- Each node is a fixed starting path, and children are made by swapping the next unvisited point into place
- The lower bound for a node is the cost of the path so far + the MST of the unvisited points + the cheapest edge from each end of the path into the unvisited points
- It starts with the `insertion+2opt+oropt` tour as the best known answer, which is usually optimal or very close, so it can prune right away
- Children are tried closest first. Once one is too expensive, all the rest are skipped
- With `--time-limit`, it checks the clock before every node and returns the best tour found so far. OPTTSP then prints a warning that the tour isn't proven optimal
- `--stats` shows nodes expanded, nodes pruned, and how close the starting lower bound was to the answer

The class keeps a reference to the distance matrix, so its constructor that takes a temporary is deleted. That makes it a compile error to accidentally pass one that would be destroyed.

### Held-Karp

`HeldKarp` is the standard O(2ⁿ n²) bitmask dynamic programming solution, limited to 20 points (about 90 MB). It doesn't share any code with branch and bound, which makes it a good independent check. The tests require branch and bound, Held-Karp, and brute force to agree on random inputs.

## Memory Layout

- `DistanceMatrix` is a single row-major `std::vector<double>` instead of a `vector<vector<double>>`. That saves one pointer lookup per access and avoids one allocation per row, which makes random lookups about 1.3x faster.
- For large inputs, even the flat matrix is slower than just recomputing the distance, since a lookup is usually a cache miss and a `sqrt` is cheap. So the heuristics compute distances directly, and only the exact solvers (small n, lots of reuse) build a matrix.
- Neighbor lists and Kruskal's edges store 32-bit ids.

## Errors

The library throws exceptions and the CLI turns them into messages and exit codes:

| Exception | Message (exit code 1) |
|---|---|
| `cli::UsageError` | `Error: Invalid command line option`, `Error: Invalid mode`, `Error: No mode specified` |
| `UnknownAlgorithmError` | `Error: Unknown algorithm '...'` |
| `InputError` | `Error: Invalid input: ...` |
| `DisconnectedGraphError` | `Cannot construct MST` |

`--svg` writes to a temporary file and only renames it to the real path once it's finished, so a failed run never leaves a broken file behind.

## Testing

- **Unit tests** (`tests/unit`): one file per component. Includes Prim vs Kruskal on random inputs (with and without zones), nearest-neighbor lists vs brute force, checks that improvers never make a tour longer, and branch and bound vs Held-Karp vs brute force.
- **Integration tests** (`tests/integration`): run the real `zoo` executable on every sample in every mode and compare to the expected output, plus checks for every error message and exit code.
- Everything also runs under AddressSanitizer and UBSan, locally with `make test-asan` and in CI.
