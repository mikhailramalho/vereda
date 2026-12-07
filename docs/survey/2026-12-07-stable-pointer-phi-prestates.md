# Pointer phis in the loop transition pre-state (#376, first step)

`anyIteration` refused every loop whose header has a pointer phi, so the
transition relation (termination proofs, `iterateRest`) gave up on `p++`
loops. A pointer phi is now admitted when the graph that feeds it uses only
GEPs, bitcasts, phis and selects and every leaf is a global or a stack
object allocated outside the loop, before its header, in the same
activation. Each such leaf names the same object on every iteration, and
none of these operations changes a pointer's object (C17 6.5.6p8), so every
reachable header value points into one of those objects. The pre-value is a
nondet choice among the objects with a fresh, unconstrained offset; one-past
and out-of-bounds offsets stay included, and the iteration keeps its own
access checks. Loops that free, reallocate or end the lifetime of those
objects, directly or in a direct callee, are refused, and so is a loop that
may copy initialisation flags under `--ub-uninit-check`. Arguments, loads,
integer casts, null, freeze and heap roots stay refused.

## Measurements

The 31 expected-true termination tasks whose prepared IR has a pointer phi
in a loop that still needs a walk, plus 13 expected-false memory tasks, 15 s,
two runs per binary in opposite orders: no verdict changed (43 timeouts and
one TRUE on both) and CPU was equal. Their pointer phis mostly come from
arguments, loads or the heap, which this step does not admit. The four new
tests gain TRUE at both widths at `--unwind 3`; their false counterparts
stay UNKNOWN.

Follow-ups within #376: argument and heap roots with a proof of a finite,
non-null object set, and loaded roots whose provenance stays covered.
