# Reuse exact prefix proofs on resumed BMC walks

## Profile

On the ten hardware-verification-bv FALSE tasks the search spends most of
its time solving base claims. At k = 19 both shift register dumps contain
634 ITEs, 852 bvsub and 714 bvadd operations and no selects or stores.
For the 8-bit register, user-mode perf sampling at 99 Hz attributed
41.89% of cycles to CaDiCaL propagation. The k = 21 safety query on main
took 17.56 s and its unwinding query 0.019 s.

A repeated claim occupies one slot. The walker ORs each new occurrence
into that slot, including the guard of the path to the occurrence.
Even an identical, already refuted disjunction is normally rebuilt into
the next query.

## Why the old disjunction can go

Let F be the retained constraints and P the guarded disjunction in the
checkpoint. After an exact UNSAT answer for F and P, every extension of
F implies the negation of P. At the next bound the claim P or Q therefore
has the same satisfying assignments as Q. This says nothing about an
unguarded assertion or its next occurrence.

Only the saved copy changes, after a bound cut with Holds status for
the individual program check. The live check, its number and all trace
steps survive. A suffix that changes the term or adds a check after
the checkpoint keeps its old handling. The next walk can merge fresh
guards into the slot as usual.

An ordinary base resume keeps global constraints. A checkpoint with a
suffix that changes them is discarded by finalizeStopped. Publishing
a delayed layout can only add constraints. A speculative chain order
can instead exclude a valid model, so both deferred verdicts and live
chain literals prevent reuse. A solver renewal replays the retained
constraints. Inductive steps with rollback scopes, candidate-bearing
bases, unwinding obligations, thread schedules, all-property reporting
and SMT dumps remain outside the optimization.

## Hardware sample

I compared 5322a1ac1 with this patch using LLVM 23.1.6, camada 0.27 and
Bitwuzla. Both binaries ran through vereda-wrapper.py for LP64
unreach-call, its default plain incremental BMC, two CPUs per task,
6 GiB address space, query tracing and 60 s wall time. A bound counts
as complete only at a reported bound cut or an actual counterexample.
A timeout in the next query shows up only in the attempted column.
Builds, other tests and profiles ran on other CPU pairs on the same
machine. Shared load can affect elapsed time.

| Task | Completed / attempted k on main | Completed / attempted k with reuse | RSS MiB main → reuse |
| --- | ---: | ---: | ---: |
| peg5 | 5 / 5 | 5 / 5 | 120 → 121 |
| shift8 | 21 / 23 | 21 / 23 | 76 → 77 |
| peg3 | 3 / 5 | 3 / 5 | 183 → 184 |
| shift64 | 13 / 15 | 15 / 17 | 80 → 88 |
| arb2 | 25 / 27 | 25 / 27 | 104 → 106 |
| arb3 | 25 / 27 | 25 / 27 | 117 → 120 |
| brp | 49 / 51 | 51 / 53 | 160 → 177 |
| gear | 77 / 79 | 103 / 105 | 334 → 391 |
| production | 77 / 79 | 79 / 81 | 187 → 193 |
| rush | 37 / 39 | 39 / 41 | 293 → 321 |

For equal work I fixed the maximum bound to the smaller completed bound
from those runs, preserving the wrapper's step of two. Each case ran twice
per binary on the same pair of CPUs, main then patch and patch then main.
The time limit for these capped comparisons was 120 s. CPU time sums
user and system time including compilation. Peak RSS is the mean of the
two per-run peaks. A bounded UNKNOWN means all requested bounds were
checked without a counterexample.

| Task | k | Main CPU s | Reuse CPU s | Mean peak MiB main → reuse |
| --- | ---: | ---: | ---: | ---: |
| peg5 | 5 | 42.51 / 43.04 | 44.53 / 45.28 | 121 → 121 |
| shift8 | 21 | 31.82 / 39.08 | 35.59 / 33.16 | 71 → 71 |
| peg3 | 3 | 2.05 / 2.09 | 2.02 / 2.05 | 112 → 112 |
| shift64 | 13 | 10.29 / 13.04 | 10.80 / 10.88 | 71 → 66 |
| arb2 | 25 | 54.89 / 64.28 | 52.09 / 59.62 | 101 → 98 |
| arb3 | 25 | 53.84 / 50.91 | 54.47 / 54.73 | 109 → 107 |
| brp | 49 | 37.53 / 36.02 | 43.00 / 39.22 | 160 → 158 |
| gear | 77 | 41.38 / 43.37 | 41.04 / 39.12 | 343 → 330 |
| production | 77 | 45.58 / 54.31 | 52.90 / 42.76 | 184 → 181 |
| rush | 37 | 71.62 / 62.31 | 69.98 / 71.32 | 282 → 294 |

Summed mean CPU time was 399.98 s on main and 402.28 s with reuse.

Each 60 s build found the expected FALSE_REACH on peg5 and timed out on
the other nine, with no wrong verdicts. In that first pair five tasks
completed more bounds with reuse. This includes the extra memory used
for those bounds. Gear went from 334 to 391 MiB in this comparison.

I reversed the order for another 60 s pair on gear and shift64. Gear
completed 77 and attempted 79 on main, then completed 87 and attempted
89 with reuse. Shift64 completed 15 and attempted 17 on both, so its
small depth increase did not repeat. Peg5 took 41.96 s and 52.37 s
wall time in the first pair. Both capped pairs also show some slowdown
there. In particular the shorter formula does not guarantee cheaper SAT
search. Both brp pairs cost more CPU and both arb2 pairs cost less.

The main benefit is repeatable progress at depth on gear. As a separate
check I ran both binaries through k = 87 on the same pair of CPUs.
CPU time fell from 78.04 to 65.11 s with similar peak memory (353.5
to 353.9 MiB). The smaller common bounds across the sample show no
aggregate speed gain. The existing schedule and defaults are unchanged.

## Controls

The native test solves two nonconstant modular square claims and checks
the checkpoint after a suffix changes one saved slot. The live terms and
trace stay intact. The unchanged proof is retired on resume while the
changed slot restores the old expression.

The late violation test reaches the same site under a fresh guard. Both
architectures produced FALSE_REACH. On LP64 I also compared the two
binaries on default, fresh solver, incremental solver, multi-property,
dump-and-solve, dump-only and k-induction runs. Each solving mode retained
the counterexample with input 41. All four dump-and-solve formulas and
all five dump-only formulas matched byte for byte.

The incremental, chain order, layout and witness CTest selection took
90.99 s with 399 passes, two existing KNOWNBUG skips on
layout_onepast_deref_loaded_fail and no failures.

Follow-up issues: none.
