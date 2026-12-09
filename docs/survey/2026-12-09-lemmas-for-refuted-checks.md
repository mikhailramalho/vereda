# Lemmas for checks refuted at an earlier bound (not adopted)

Issue #1238 supposed that incremental BMC solves every refuted check again from
nothing at each later bound, and proposed asserting `not expr` after each UNSAT
answer of `decide`, as the split path of `checkJoined` already does.

## The cost is not there

Probe: M assertions of `(a+b)*(a+c) == a*a + a*c + b*a + b*c` on the low W bits
of fresh nondet values, then the same assertion on loop state in
`for (i = 0; i < n; i++)` with nondet `n`, under `--max-k-step 16` (bounds 1, 2,
4, 8, 16). Solving time per bound on main, in seconds:

| M | W | bound 1 | 2 | 4 | 8 | 16 |
|---|---|---|---|---|---|---|
| 0 | 4 | 0.10 | 0.13 | 0.40 | 0.64 | 0.74 |
| 8 | 4 | 1.08 | 0.16 | 0.57 | 0.67 | 1.61 |
| 32 | 4 | 4.02 | 0.18 | 0.37 | 0.63 | 1.01 |
| 0 | 5 | 0.71 | 0.91 | 3.75 | 7.56 | 11.87 |
| 8 | 5 | 8.89 | 1.08 | 3.44 | 5.76 | 12.01 |

The M prefix checks cost about 0.13 s (W=4) or 1 s (W=5) each at bound 1 and
nearly nothing afterwards: bound 2 takes the same time with 32 of them as with
none. Bitwuzla runs with `bv-cnf-scope=permanent`, so the clauses of a check and
what the SAT solver learned refuting it outlive the pop. The loop check's time
grows with the iterations a bound adds (1, 1, 2, 4, 8), not with the bounds
already done.

## The lemma, measured anyway

With `s.addConstraint(s.mkNot(g.expr))` after each UNSAT answer of
`checkIndividuallyPhase` under incremental BMC, user-mode instructions of the
whole run (`perf stat`, in 1e9; the machine was loaded, and instruction counts
repeat to within 0.1%):

| Probe | main | with lemmas | ratio |
|---|---|---|---|
| M=0 W=4 | 6.32 | 6.23 | 0.99 |
| M=32 W=4 | 19.73 | 20.17 | 1.02 |
| M=0 W=5 | 74.64 | 62.82 | 0.84 |
| M=8 W=5 | 84.88 | 89.46 | 1.05 |

On the 34 runs of CORE tests that solve for 1 to 30 s in incremental mode with
Bitwuzla (suites vereda, esbmc, esbmc-bitwuzla, esbmc-floats-regression), 30 kept
their instruction count to within 1%, with the same verdict everywhere. The
others:

| Test | main | with lemmas | ratio |
|---|---|---|---|
| esbmc/gcc_popcount_01 (`--k-induction`) | 10.17 | 6.78 | 0.67 |
| vereda/memtrack_list_linked (valid-memsafety) | 38.15 | 26.36 | 0.69 |
| vereda/return_address (`--max-k-step 8`) | 10.21 | 9.93 | 0.97 |
| esbmc/vla_size_slice_type_only (`--max-k-step 6`) | 15.24 | 19.47 | 1.28 |

Two runs gain a third and one loses 28% (38% in solving time, 5.08 s to
7.01 s). The change moves Bitwuzla's search rather than saving repeated work,
as #452 found for other lemmas, so it is not adopted. The lemma itself is sound
wherever it is asserted at the scope of the query that proved it: it follows
from the constraints there, a pop removes it with them, and a renewed solver
replays only the constraints `Terms` recorded.

Follow-up issues: none. #1238 can be closed as not measured.
