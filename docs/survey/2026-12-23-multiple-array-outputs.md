# Summarise independent array outputs

The [array diagnosis](2026-12-23-array-memory-reductions.md) identified
five cases with multiple destinations. The initial fill of revcpyswp2
writes independent nondeterministic values to two arrays. Its next loop
reads those arrays in reverse order into two others. Two more loops swap
the latter arrays. The first loop already defeated the single-output
frame check.

The walker proposes at most one base per concrete object, using the
first index for a proposal when needed. It checks each reachable store
against the union of the advancing cells and every read against all
outputs at a different iteration. The stride, element width and span
proof are shared. The field-layout check applies to each object.
Each output keeps the last matching store under its guard. Computing
all guards and values before installing the memory lambdas preserves
the pre-swap values. The representative walk still checks the body.

## Measurements

With the ILP32 unreach-call wrapper, incremental BMC and k-induction,
4162b1b3a timed out after 60.18 s on revcpyswp2. This branch summarised
all five loops and proved the task at bound one in 0.41 s. Peak RSS
fell from 767,508 to 49,192 KiB.

The 95-row array-invariants list used the same wrapper with each task's
architecture and property, two CPUs and 60 seconds per row. The combined
baseline c6910e160 includes pending array improvements.
For this comparison only, the frame change was integrated with the
existing tile and carried-cell paths. The published branch is standalone.

The baseline had 72 TRUE, one FALSE and 22 timeouts in 1,390.70 summed
wall seconds. The change had 73 TRUE, one FALSE and 21 timeouts in
1,334.90 summed wall seconds. Neither run gave a wrong answer. Only
revcpyswp2 changed verdict, from timeout to TRUE in 0.40 s.

The focused loop, summary, array, lambda, tiling and reduction selection
passed 696 tests with 10 skipped, including reruns. A previous test
required an unwinding failure on two conditional outputs. It now requires
both summaries and a proof at bound one. Another requires only the middle
of three loops to summarise. New 32-bit and 64-bit tests cover swaps,
guarded writes, an internal violation, cross-iteration dependence and
an alias that overwrites a previous cell.

## Other destinations

The prepared IR of both array_init_pair_symmetr cases calls a helper
that can abort before writing. A local diagnostic removing those calls
lets all three loops summarise. The second task then admits a violation
because it needs the missing relational and magnitude constraints.
A summary of successful iterations must preserve those conditions.

Both tcpy loops store in opposite directions in one object. Removing the
reverse write in a diagnostic lets array_tiling_tcpy summarise and expose
the missing half. In tcpy the signed SIZE/2 bound still blocks the
forward-only loop. Changing that diagnostic loop to cover SIZE lets all
three loops summarise. None of these diagnostic edits were used in the
measurements.

Follow-up issues: #1439
