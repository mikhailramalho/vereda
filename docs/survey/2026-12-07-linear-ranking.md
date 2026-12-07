# Linear ranking functions for termination (#40, first step)

`analysis::Prover::visit` proves a loop terminates when SCEV bounds its
backedge count or an object bound does; otherwise Vereda falls back to BMC,
which cannot show termination of an unbounded loop. After that audit fails,
the driver now calls `walker::ranking` (`src/walker/ranking.cpp`).

It takes an entry function with integer arguments only, exactly one
unnested loop, only integer instructions that are total once poison flags
are stripped, and no calls besides `__VERIFIER_nondet_*` and
`__VERIFIER_assume`, so the loop is the program's only way not to end. From
the existing arbitrary-iteration transition relation it tries, signed and
unsigned, each integer header phi, its negative, and the sum and difference
of every two phis, widened by two bits first so the rank itself cannot
wrap. A candidate is accepted only if `next ∧ ¬(rank(post) < rank(pre))` is
unsatisfiable: a strictly decreasing value in a finite ordered set cannot
decrease forever. Discovery is incomplete; acceptance is exact. Pointer
arguments are refused because the walker assumes `argc >= 1`, which C17
5.1.2.2.1 does not promise. No signed-overflow assumption is used.

## Measurements

All 1,588 expected-true termination tasks plus 30 expected-false ones,
property-file defaults, 2 s, two runs per binary in opposite orders: 30
tasks go from timeout to TRUE in both runs (among them
termination-crafted/Copenhagen, speedpldi4, wise, ChenFlurMukhopadhyay
Ex2.20), none lost, no false task answered TRUE, and CPU fell from 2,282 s
to 2,174 s.

Follow-ups: several and nested loops, with invariants valid at every entry;
ranks over memory; coefficient synthesis beyond unit coefficients (the LP
of #40).
