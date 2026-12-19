# Guarded escape traversal after review (#2245)

## Shared provenance graphs

A memcpy followed by a conditional join creates a provenance diamond. Walking
only store and choice edges topologically still revisits its shared descendants
when provenance-copy edges start a new traversal. Repeated copies amplify that
cost exponentially.

The traversal now uses one DAG keyed by array, source object, destination object,
and indexing mode. Copy edges participate in discovery and parent counting.
Incoming path guards are joined before processing a state. For a fixed object
pair, each state and edge is processed once, including nested provenance copies.

Overwritten indices travel with the same traversal. At a merge, only indices
written on every live incoming path remain in the set. Copy edges reset this
set because their index domains may differ. This preserves conservative pointer
reachability while avoiding a second traversal of each overlapping subgraph.
The set has the existing fixed size bound; dropping entries can only retain
additional possible escapes.

## Absolute addresses

Object zero also represents non-null absolute addresses. Opaque provenance
metadata must retain this target even though ordinary null pointers need no
escape edge. Both ordinary and independent provenance choices now include
object zero. A unit case stores an allocation pointer at an absolute address and passes
that address to an opaque call. A later opaque call can still change the
allocation after its value is restored between calls.

## Regression coverage

The memcpy regressions exercise 16 and 20 iterations with a 30-second subprocess
limit. A timeout fails these cases. Unknown indirect calls use nondeterministic
function addresses, with no undefined helper functions. Native sanitizer checks
use a concrete external implementation that retains a pointer and changes its
pointee on later calls.

## Measurements

Three-run serial wall-time medians include front-end invocation. The first two
inputs use existing LLVM IR; the other rows compile C.

| Input | Main median (s) | Final median (s) | Main → final verdict |
|---|---:|---:|---|
| 27_exStbFb | 2.324 | 2.581 | FAILED → FAILED |
| 32_floppy | 35.520 | 35.780 | FAILED → FAILED |
| 34_llvm_01 | 1.340 | 1.125 | FAILED → FAILED |
| memcpy_false_16 | 0.182 | 0.458 | FAILED → FAILED |
| memcpy_false_20 | 0.187 | 0.622 | FAILED → FAILED |
| memcpy_safe_16 | 0.178 | 0.194 | FAILED → SUCCESSFUL |
| memcpy_safe_20 | 0.178 | 0.203 | FAILED → SUCCESSFUL |

Median verifier walk times for the failing memcpy variant were 0.046 s at
16 iterations and 0.071 s at 20. The safe variant took 0.016 s and 0.023 s.
These samples remove the exponential behavior seen during review; solving
time need not grow linearly even though shared graph discovery is bounded.

The suffix replay cases require an actual summary before the later checkpoint
replay. Their original summary-message expectations are retained. An earlier
explanation attributing their failures to a new exact-execution path was wrong;
removing those expectations did not validate the intended replay behavior.

## Initial validation (before restoring summary coverage)

The named memory/opaque/escape regression selection completed in 73.68 seconds:
1104 selected cases, 1035 executed passes, 69 skips, and zero failures.
The standalone provenance unit passed. The four suffix replay runs at that
point had weakened diagnostic expectations, so those results did not establish
summary replay coverage.
All 188 recorded review probe runs preserved their PR verdicts. The issue
reproducer returned SUCCESSFUL. Native ASan/UBSan runs agreed with both new
C regressions at 16 and 20 iterations.

The inherited direct opaque-call programs were also checked at both lengths:
failing walk times were 0.046/0.073 s; safe walk times were 0.017/0.024 s.
The expected FAILED/SUCCESSFUL verdicts were preserved.

## Restored suffix-summary coverage

The original suffix replay expectations are restored. The investigation in
[the guard-folding analysis](2026-12-19-suffix-summary-guard-folding.md) isolates
the trigger to symmetric disjunction folding activating an existing loop
shortcut, and describes the structural condition that preserves summary replay.
The pointer graph and escape conditions remain intact.

The corrected build passes both named selections: zero failures among 1104
memory-related and 357 summary/array-loop cases, completed in 104.81 seconds
under one 295-second limit. All four original suffix replay expectations pass.
The 164 FALSE verdict review runs and the four memcpy verifier runs preserve
their expectations; native sanitizer reruns agree.

Symmetric Or-chain reductions are now explicit in Terms::joinGuards at memory
reachability merges. Ordinary Terms::lor preserves its established solver
formula shape after the floating-point regression described in
[the disjunction analysis](2026-12-19-reachability-disjunctions.md). The guarded
copy DAG and escape conditions are retained.

Follow-up issues: none
