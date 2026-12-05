# Join guards meeting a folded compound condition

Recorded 2026-12-05. Adopted.

The SV-COMP task ldv-linux-4.2-rc1 `08_1a-drivers--md--md-cluster.ko`
(unreach-call, expected false) was solved before the 2026-12-04 BenchExec run
and then ran out of memory (6 GB). On main (25febe36) bound 1 is too small,
bound 3 walks in 12.0 s and 464 MB, and Bitwuzla then grows to 5.2 GB in
about 40 s: the memory goes to the solver, at bound 3, in CaDiCaL search and
the AIG table of the lemmas it bitblasts (perf). The walk is unchanged
across the regression.

Bisecting main between b1dabb4f (solved: walk 12.2 s, solve 3.0 s, 608 MB)
and ebbd4b6d with the task's verdict within 60 s found 7900d663, "Fold
pointer equality under the path's facts" (#792). Logging each pointer
equality that `assuming` changed, and undoing them one at a time, showed one
fold alone does it: `join`'s `cinfo == NULL` after `kzalloc`, whose
`ldv_malloc` returns null when its nondet int is not 0. Unfolded, the
comparison was `not Gs`, Gs being the guard of the block that returned the
object (the path's guard and `n == 0` and `malloc_succeeds`); folded under
the facts it is `not (n == 0 and malloc_succeeds)`. The guard after the
call is the return's join, `(G and not n) or Gs`. With `Gs` as the branch
condition, `land`'s absorption gave back Gs; with the folded pair it built
`((G and not n) or Gs) and (n and ms)`, equal to Gs but not Gs, and every
term guarded by it after that point was built under a guard whose spine the
folds could not look up. The two formulas differ by under 0.2% (22.04 vs
22.01 MB at `--unwind 3`), but the object numbering and guards after the
call differ, and Bitwuzla went from 3 s to out of memory on it.

`Terms::land` now settles a condition of the form `a and b`, or its
negation, by its two operands on the guard's spine (`Terms::settles`), and
drops an arm of a join's guard that contradicts the condition: `(x or y)
and c` is `y and c` when x settles c to false. The guard after the branch
is again Gs itself. Both parts are needed: with `settles` alone the task
still runs out of memory, and the arm rule cannot fire without `settles`,
as `n and ms` is not a literal of either arm.

With the change the task gives VERIFICATION FAILED in 15.9 s (bound 3: walk
12.1 s and 458 MB, solve 2.4 s and 521 MB, 535 MB peak RSS), against out of
memory after 55 s on main. The bound-3 formula has 40 fewer `and` nodes than
main's. On the 17 tasks of the previous BenchExec triage, run side by side
at 120 s, no verdict changed except this task and seq-pthread
`cs_read_write_lock-2`, which went from a timeout to FAILED in 58 s (both
runs shared 10 cores, so the time is rough). `ctest -L vereda` and the
esbmc-linux and esbmc-k-induction suites pass; `tests/boolean_facts.cpp`
covers the fold.

Follow-up issues: none filed; whether `settles` should also look inside
deeper conjunctions (more than one level of `and`) is open, but each level
costs two more spine scans on every `land`, and nothing measured needs it.
