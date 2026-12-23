# Recheck post-loop expressions at the header

Baseline 1e907211e (#2542) proposes an integer interval or a floating
comparison when a single loop register is checked against a constant.
After an inconclusive unreach-call step, also propose a scalar comparison
over multiple header registers or a value fixed on entry. For a sentinel
search, the missing fact is the comparison between the current cursor and
the index where the program placed the marker.

Walk the operand DAG in postorder, retaining exact LLVM widths, signed
predicates and the polarity of the original check. A single-input exit
phi forwards a register. Other inputs must be parameters or must strictly
dominate the header. This lets a saved value from a previous load remain
an SSA input without repeating the memory access. Arithmetic proposals
use bit-vector semantics, including wraparound. Reject shifts with unknown
or invalid counts. Only the direct constant comparison takes the original
range path. The existing candidate evaluator substitutes each arrival's
registers and checks initiation and preservation before using a proposal
in a proof. A failed proposal is discarded. No extra havoc or assumptions
are introduced.

Products and divisions stay out of the reconstructed arithmetic. A first
prototype reconstructing a product in a wrapping x + 3*y <= n probe spent
over 15 seconds in step solving. Leaving out that proposal kept the median
time for three bounds near 81 ms versus 83 ms on the baseline. Both runs
were inconclusive. Precomputed inputs such as a multiplication dominating
the header are still available.

## Controls

On LLVM 23.1.6, the symbolic sentinel search, two-register inequality and
modular sum with a symbolic limit went from UNKNOWN through bound 3 in
ILP32 to proofs at bound 1. LP64 also proved the three controls at bound
1. The negative cases violate the proposed comparison at entry or after
a later transition and still fail verification.

Seven alternating pairs with a maximum bound of 3 measured the cost of
proposing a comparison that does not hold on entry. On
loop-zilu/benchmark05_conjunctive the median verifier time was 527 ms
before and 531 ms after, including 26 and 32 ms of inductive step solving.
On loops-crafted-1/mono-crafted_9 the corresponding medians were 131 and
120 ms, including 96 and 77 ms of step solving. All runs returned UNKNOWN.
Measurements are local under concurrent load.

## Nightly misses

From the December 23 scan of expected TRUE misses, take the 21 tasks
classified as symbolic, relational or affine outside goblint-coreutils
and nla-digbench-scaling. Run both builds with the task's data model,
incremental BMC, k-induction, unreach-call and witness generation through
vereda-wrapper.py, alternating order with a 60 second limit per run.

All 21 reached the limit on #2542. Two now prove at bound 1. In
array-examples, standard_sentinel-2 took 521 ms wall time and 58 ms
verifier time, and standard_sentinel.i.v+cfa-reducer took 519 and 63 ms
respectively. The correctness witnesses contain no source invariants
for these internal candidates. The other 19 still hit the limit.

The local k-induction, candidate, loop invariant and witness selection
had 2,359 passes, 407 skips and no failures. The guarded witness test
ran separately with LLVM 23 Clang.

Follow-up issues: none
