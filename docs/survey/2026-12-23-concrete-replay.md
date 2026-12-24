# Private input trials

Four candidate sources called the base checker with long argument lists and
encoded the input policy through combinations of nullable fields. They now
use one private trial runner. Each attempt owns its cursor and any folded
prefix. A confirmed non-unwinding violation still goes through ordinary
solving and witness emission. No candidate trial proves safety.

The walker consumes a tagged input sequence. Finite closure checks call
sites in order and follows the proposed edges until more than one successor
is feasible. A leak proposal fixes just the first occurrence of its site.
An exact floating model supplies IEEE bits of the right width and must be
exhausted with a concrete failed check. Floating proposals round the common
or site-specific value at each call and supply zero for integer inputs.
Only these proposals can stop the remaining trials when the varying input
was never read. The existing property-specific leak filters and prefix
folding choices are unchanged.

Lasso checking, violation witness reconstruction and correctness witness
induction have different proof obligations and stay separate.

## Validation

Compared Release builds of 98c399668 and this change using LLVM 23. The 58
runs selected by `vereda/(float_(candidates|model_replay|probe)|kinduction_state_(closure|counter)|cleanup_join|memtrack_join)`
matched in exit status, replay diagnostics and reported property failures.
With witness output requested, both produced the same 52 YAML witnesses
after excluding metadata. Neither emitted a witness for the two bounded
UNKNOWNs or four memtrack failures. All 58 regression runs also passed
their original expectations.

The new native cursor test checks independent cursors, repeated calls,
unrelated sites, divergent paths, exhausted tuples, wrong widths, NaN
payloads, signed zero, site overrides and i1 inputs.
Across the replay controls, cursor test and broader floating-point,
cleanup, witness input and k-induction selection, 2,334 tests passed and
25 were skipped. This includes rerunning kinduction_incremental after
building its missing executable.

Follow-up issues: none.
