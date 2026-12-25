# Take a point the float boxes reach as the counterexample

In the base case, the branching box search can reach a point where a claim
fails. That point was only logged, and the exact solver then searched for a
failing input from the start. In the k-induction run of 2026-12-24, 22 tasks
reached a point this way and 13 of them ended without an answer.

The inputs are now fixed to the point in the exact solver, which completes
the run and says whether the claim fails. Its model is the counterexample,
so no verdict rests on the interval arithmetic. If the solver finds no such
run, the exact query follows as before. A reached unwinding cut is checked
as before, since it only asks for a larger bound.

Processor time in seconds with the wrapper and k-induction, limit 60 s:

| Task | Before | After |
| --- | ---: | ---: |
| prop_bool_v21_c21_unsafe | none | 4.5 |
| prop_bool_v21_c62_unsafe | none | 5.8 |
| prop_bool_v13_c65_unsafe | none | 7.1 |
| prop_bool_v21_c105_unsafe | none | 7.9 |
| prop_bool_v55_c110_unsafe | none | 48.7 |
| sll_4x4x4x1_case_2_unsafe | none | 55.3 |
| batchnorm_1_unsafe | 6.0 | 0.8 |
| prop_bool_v8_c8_unsafe | 26.4 | 16.6 |
| square_1+soft_float (5 tasks) | 3.2 to 4.0 | 0.3 to 0.4 |

The other two that had an answer keep it (cast_union_tight, batchnorm_5).
Seven of the 13 still have none.

Two costs of the box search remain. The branching pass has no bound and
runs before the exact solver, which hides proofs the solver finds quickly:
`logistic_0_safe` took 1.3 s before the search existed. The first pass takes
over a minute on `busybox/sleep-2` under no-overflow.
