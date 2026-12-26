# Array transformations in an induction prefix

The original #2751 gave independent integer stores a byte-range havoc.
That avoids retaining every input and byte, but forgets how to represent a
masked input, a conditional store or a value computed from another array.
The revised proof reuses the ordinary loop summary's representative body,
input arrays, filters, guarded outputs and memory lambdas.

## Proof

ScalarEvolution must establish a finite count for every axis. Each loop
has a unique exit from its header. The next header dominates the enclosing
latch, so every outer iteration enters the next dimension. The enclosing
levels must have no effects, calls or fresh inputs. The existing effect
audit still applies to the whole nest. The walker evaluates the scalar
exit at the outer trip count, as before.

An arbitrary ordinal below the product of the counts determines all
coordinates by quotient and remainder. The walker binds the corresponding
header values, then visits the original innermost body. A nondeterministic
call gets its own array indexed by that ordinal. All uses of one input at
the same visit see the same value. Store guards and filters are handled
by the same code as in one-dimensional summaries. The filter need only
preserve accepted tuples because this is a proof over completed executions.

For each stream, its affine byte displacement on one axis must clear the
entire footprint inside that axis. The span and count must fit the pointer
width. Entry checks establish a concrete object, alignment and sufficient
space. Each output has one stream, and the input objects are disjoint
from all outputs. An unproved dependence keeps the original walk.

For a linear read, the proven address is the start plus the ordinal times
the stride. Reconstructing that address from row and column divisions
pushed add-2-n-u past a local 60 s limit. The direct address avoids these
divisions. A padded output needs the inverse mapping from physical offset
to coordinates. A coordinate outside its dimension identifies a hole,
where the lambda preserves the old data and provenance. An untaken store
does the same. The IR, selected loop, base checks, witness path, induction
schedule and storage budget are unchanged.

## Measurements

Release, LLVM 23, ILP32, unreach-call, incremental BMC and k-induction
through vereda-wrapper.py. Both tasks previously exhausted the retained
storage budget before the first step reached its solver.

| Task | Original #2751 | Revised summary |
| --- | --- | --- |
| add-2-n-u | Base proof at 1001, 1.37 s, 68 MB | Induction proof at 1, 0.64–0.73 s, 62 MB |
| max-2-u | No verdict at 60 s | No verdict at 60 s |

The second program initializes 1000 of 1500 rows. Both later loops read
all 1500. The summary preserves the remaining 500 rows. Its first step
reaches the solver, but the nested reduction still lacks a proof. LLVM
reported header exits on all twelve loops across the two tasks, so #2752
does not explain the remaining gap.

On 30 local controls at each of ILP32 and LP64, the original branch
(c8a40bc25) proved one, found 15 violations and left 14 without a verdict
at bound 513 or the 8 s measurement limit. The new code proved 12 and
found the same 15 violations. This includes one through four dimensions,
masked and assumed values, symbolic reads, transformed arrays, guarded
stores and strided and padded layouts. Three ILP32 violation witnesses
differed only in UUID and time, including the carried-row dependency
that requires fallback.

A separate integration build with #2719 at
618356712ba9a59dc1021136879ef33bda289ef0 proved both a maximum and a
minimum at bound 1 on both widths. These controls use two-dimensional
initialization and one-dimensional scans. Neither proof is available
with this branch alone. Stopping the producer one element early prevented
all four proofs. The read-prefix implementation remains in #2719.

## Review against main c4da7ad83

If a replay is available, a filtered loop retains its exact joint state.
For instance, replacing every rejected input with a fixed value can lose
the relation between a cell and its row and column. The three controls
using a varying lower bound, a bound depending on two indices, and a
conditional assumption each proved at bound 1 at both widths.

When all streams have the same padded projection, use their physical
cell number as the iteration index. The span bounds the outer coordinate.
Each inner coordinate must still be inside its axis. Apply this guard
both to the representative body and to each installed output, including
a filtered output whose written guard was replaced. The direct physical
read then preserves source and destination correspondence without
composing the inverse projection with the source address.

With ILP32, incremental BMC and k-induction, the 20 array-multidimensional
tasks had seven proofs on both builds within 12 seconds each. The 60
standard ground tasks with unreach-call in array-examples had 27 proofs
and 19 violations each within six seconds per task. No benchmark changed
verdict or gained a solution. The reviewed branch lost copy-partial-2-n-u.
It now proves at bound 1 in 3.0–3.1 seconds of verifier time, still slower
than main's 0.6 seconds at bound 501. Add, copy, diff and init on the
dense two-dimensional examples also prove at bound 1.

Among 33 local controls at bound 513 and eight seconds each, main proved
seven on ILP32 and the revision proved 15. Both found the same 15
violations. LP64 matched the revised ILP32 verdicts. Two additional adverse controls at each width checked shared
row padding, distinct store guards, the first cell beyond the span and
a common fresh value. The safe versions proved at bound 1 and changing
the expected value of a hole exposed the violation. All 87 focused
regressions passed.

Giving existing exact replay priority on every finished loop restored
the base proof on the partial copy but also lost the dense addition
proof at bound 1 to retained storage exhaustion. Giving it priority
only on padded footprints still needed the division queries. The base
has completed the dense initializer at that point, but the partial
copy has no completed replay available.

Follow-up issues: #1736, #2752
