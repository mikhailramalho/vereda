# Retry path equalities only when needed

sumt7-9 already prove their in-loop assertions by induction. Eager path
sum equalities add a redundant checked obligation: the step has three
checks instead of two. Both versions use one step with no candidate drops;
the walk stays at 2-3 ms, while solving becomes much slower.

Move path-equality proposals to the existing inconclusive-step retry.
Ordinary proofs finish first; loops needing a joint equality still receive
it through the same entry and preservation checks.

Local paired CPU seconds on the same cores, not CI predictions:

| Task | Pre-#1213 | Main | Revised |
|---|---:|---:|---:|
| sumt7 | 36.41 | 108.39 | 36.76 |
| sumt8 | 33.43 | 271.94 | 33.33 |
| sumt9 | 57.43 | 232.24 | 57.51 |

Pre-#1213 is 7fd5bf67; main is 4e10a8a4. All runs complete with TRUE.
The six earlier gains (sumt2-6 and fragtest_simple) also remain TRUE; their
new initial inconclusive solves take 4-23 ms locally.

Validation: 3,710 own tests pass with five existing skips, 12 active
imported induction tests pass, and all 19 focused staging/false/wrap checks
pass. Issue #1211 remains open for bhmr2007 and half.
