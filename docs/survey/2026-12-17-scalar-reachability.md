# Propagating one unexposed scalar across calls (#1980)

I repeated the nine historical allocation misses from the
[earlier screen](2026-12-16-invariant-global-loads.md) with SV-Benchmarks
eb5dbd4c, LLVM 23.1.6 and Vereda 47e6c214d as the baseline. Nine workers
ran the .i files through vereda.py with the unreach-call property file,
--incremental-bmc and --k-induction, no explicit bound, 4,000 MiB address
space each and a 60 s wall limit including compilation. Eight baseline
runs reported historical allocation at k=1. Index 40 timed out solving
the first base case before the step.

| Sample indices | Obstacle in the static proof | Baseline | With this change |
| --- | --- | --- | --- |
| 7, 37, 85 | Stores to the compared scalar | 3 timeouts | 3 TRUE |
| 95 | Register-only assembly | Timeout | TRUE |
| 13, 56, 83 | Variadic formatting model | 3 timeouts | 3 timeouts |
| 40, 59 | No branch to prune, trap or assembly present | 2 timeouts | 2 timeouts |

The four successes took 0.61 to 0.92 s each on a shared machine. These
are selected misses, so the counts do not estimate full-suite coverage.
The call traversal in the formatting cases reaches va_start, va_end and
the unsupported conversion marker. That observation does not establish
that any execution actually uses an unsupported conversion.

A second traversal tracks the first compared writable scalar with only
direct simple whole-object accesses. Each reachable program point has a
constant or an unknown value. A conflicting input loses the constant and
reopens the point. This applies to loop headers, function entries and
return continuations. At index 85 the stores survive in the module but
the traversal never needs to execute them. At 7 and 37 it must propagate
the updates across calls. Loads use the value at the instruction, and
mutable loads outside the current straight-line segment remain unknown.
Sharing return facts across callers can lose precision. It keeps the
analysis independent of recursion depth.

Register-only assembly follows the walker's memory effects and leaves its
outputs unknown. The proof still requires a pruned branch. In a diagnostic
traversal that continued past rejected calls, 40 and 59 never reached an
error call even without pruning. The change preserves the existing fallback
for those cases and for unaudited effects.

The early proof emits an empty invariant set. In witness_global_safe the
induction path provides a loop fact about s, so the regression explicitly
requests that path with --multi-property.

Follow-up issues: #2001, #2003
