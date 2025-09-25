## MST / FASTTSP / OPTTSP Solver

Single-binary solver supporting:
- **MST** with area rules (Safe/Wild/Border) via Prim-style relaxation.
- **FASTTSP** using an insertion heuristic to grow a tour.
- **OPTTSP** branch-and-bound with MST-based lower bound + nearest-neighbor candidate ordering; seeds with FASTTSP. 
