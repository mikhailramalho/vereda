# Resuming an inductive step after global constraints

A patch let the inductive step resume its checkpoint after the checked suffix had added
global constraints, instead of rebuilding the step. All 26 dumped queries matched fresh
walks, but no task got faster on a 60-task sample, so the patch is not adopted. Resuming
would only pay where suffix rebuilds dominate the step's time.

## How often the step rebuilds

On main at 342214651, 12 of 60 ILP32 tasks that entered the step hit the
constraints-epoch guard: 116 drops in 1,505 timed step walks. In 104 cases a higher bound
rebuilt the step. Those walks took 33.942 seconds and their solves 374.994 seconds. The
walk figure includes the new iterations a resumed walk also has to run.

Of the drops, 114 came from a lambda-array preservation equation in `Terms::uncached`.
The other two came from `Terms::floatingPoint`: NaN propagation from a floating-point
operand and the exclusion of NaN for integer-to-float conversion. The two rebuild
regressions also reach the allocation-layout assertion in `Memory::allocate`, which
orders and aligns the new base and prevents address wraparound. A missing resume message
alone cannot tell these causes apart: a changed candidate list or a loop shape without a
checkpoint also starts a fresh walk.

## What the patch did

The patch touched 10 files, 172 lines added and 24 removed: the encoder, term builder,
memory and walker, the incremental unit test, and the two rebuild regressions.

It kept a constraint store apart from the checkpoint. A step checkpoint records the
prefix lengths of the solver assertion list and of the exact division and floating-point
equations. If any of them grows while the step checks an iteration, its exits, its
callers' code or the current bound's queries, advancing the bound trims all three and
renews the solver on the same term arena, asserting only the prefix. This also drops
solver lemmas derived under the suffix. A resume with no new constraints keeps the live
solver, and BMC keeps its epoch guard.

The prefix also owns the object layout frontier, the published base and size rows, the
objects' identities and fresh-symbol numbering, restored together. Otherwise a row
asserted for an allocation in the old caller suffix can restrict a different allocation
that reuses its object number.

A cached term can skip the work that first asserted an equation. Rollback therefore
removes suffix entries from the term interner, restores the prefix's lambda definitions,
constrained reads and bounds, clears derived caches and reinstates the outside array of
each kept partial havoc. The encoder drops cached path simplifications, and the walk drops
both SAT and UNSAT guard answers, since a guard infeasible under the dropped suffix can
become feasible again.

The walker's own rollback restores the frame, bindings, checks, hypotheses and input
numbering. Replaying the formerly checked iteration as a hypothesis thus starts from the
same prefix assertions, definitions and allocation data as a fresh walk, and each new
constraint is built in its own walk order. Exact solving and SMT dumps see only the
equations of that bound. An earlier trial kept suffix array equations alive for cached
reads; here the reads and equations share one rollback point.

## Formula and verdict checks

The safe regression uses a reachable cycle between 0 and 5. Its interval contains 4, so
the first step is inconclusive and the proof at bound 3 goes through rollback. The false
regression resumes at 3 and reaches the error in the base case. It now creates the
symbolic size table before a callee loop, so a row used for a 16-byte caller allocation
is reused for an 8-byte callee allocation at the next bound. Keeping the old assertions
wrongly proves this program safe at bound 3 on both widths; dropping them leaves the step
inconclusive, and the later base case finds the error.

Each query was compared with the one a fresh walk builds at the same bound, both holding
the global assertions and the check disjunction. Byte-different dumps were parsed in one
Z3 context and the exclusive-or of the two conjunctions checked. All 26 queries matched:
15 byte-identical, 11 with an UNSAT exclusive-or. They cover both widths of all three
regressions at bounds 1 and 3, and five ILP32 sample tasks through bound 7
(`partial_mod_count_4`, `freire1_valuebound20`, `standard_copy4_ground-2`,
`array_mul_init`, `copysome2-1`). The floating-point task succeeded in the base case at 7;
the other four gave UNKNOWN at the bound limit and went through a second rollback. With
the old assertions kept, the same check gave SAT at 3 on both widths. The incremental unit
test also checks removal of a contradictory suffix fact, replay of an array definition and
keeping an earlier partial havoc.

The Vereda suite had 5,115 passes, 11 skips and no failures. LP64 Clang ASan/UBSan runs
agreed with all three C verdicts, and ILP32 sanitizer runs agreed under qemu-i386.

## Sample

The sample has 40 unreach-call and 20 no-overflow task/property pairs, picked from tasks
that entered induction in earlier logs and shuffled with seed 1078. Three now finish in
explicit-state search and were replaced. It covers loop-invgen (20), nla-digbench-scaling
(8), array-industry-pattern (8), array-programs (7), eca-rers2012 (6), nla-digbench (5),
array-examples (3), loop-acceleration (2) and loops (1), and measures only this set.

Both runs used Bitwuzla, the YAML input and property, `-m32 --incremental-bmc
--k-induction` and a 60-second limit; timings sum completed walk and solve intervals, so a
walk or solve cut off by the limit counts no time. No input called a C library model:
on all 60 inputs the two prepared IR files differ only by LLVM's frame-pointer flag and
metadata numbering.

| Quantity | Main | With the patch |
|---|---:|---:|
| SUCCESSFUL / FAILED / timeout | 29 / 3 / 28 | 29 / 3 / 28 |
| Timed walks / reported resumes | 1,505 / 1,083 | 1,476 / 1,158 |
| All completed step walks (s) | 167.105 | 171.615 |
| All completed step solves (s) | 733.719 | 761.196 |
| Matched former rebuilds, walk (101 bounds, s) | 31.600 | 35.013 |
| Matched former rebuilds, solve (95 completed pairs, s) | 290.157 | 317.168 |

Of the 104 rebuilds, both versions finished the walk at 101 matching bounds, and the
patch resumed at all 101. The other three had no matching finished walk before the
timeout. All conclusive verdicts agreed with the task properties. Problem11_label00 went
from timeout to FAILED and geo1-ll2_valuebound100 from FAILED to timeout; neither hit the
epoch guard on main, and run again both versions timed out on both tasks.

The step loses its checkpoint often, but resuming does not make it faster: the 101
comparable walks took 3.413 seconds longer. In sequential induction, resuming the concrete
prefix still leaves a fresh arbitrary-header obligation at each bound, and restoring the
term and solver state costs time too. Rebuild timing alone would have overstated the gain.

Follow-up issues: #1078 stays open for separating the cost of rebuilding the arbitrary-header obligation in sequential induction from restoring the array term tables and solver.
