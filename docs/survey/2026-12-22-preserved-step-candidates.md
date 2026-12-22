# Keep proved candidates across entry-bound retries of one step

On the ECA and combination FALSE tasks the k-induction step at bound one
takes most of the 60 s, and the base never gets past bound one or three.
A typical step (Problem06_label24) checks 32 interval candidates of the
form `@a7 in [0,2)`, one query each (about 0.25 s apiece after a 4 s
first query), then finds `reach_error` satisfiable. The model reaches the
probe of an unsigned entry bound, so the step proposes that global and
walks again. The second walk rechecks the same 32 candidates, which all
hold again, and so does every later round, until no new global is
proposed. Each round costs a 3 s walk and 12 to 20 s of solving, of which
the candidate queries are about half.

The retry changes nothing but the hypotheses. The bound, the inner
transitions, the candidate list and the rejected bounds are the same, and
the walk assumes the new entry bounds at the header.
A preservation proof `C and H1 and T implies C'` stays valid under the
stronger `H2`, which implies `H1`, for the same transition `T`. The step
now records, after an exact decision on the whole walk, the ids of the
candidates whose checks hold (`Candidates::preserved`). When the round
ends by proposing entry globals, the next walk still assumes those
candidates at the header but does not claim their checks again. Any
other retry (a dropped candidate, a rejected entry bound, an inner
transition, a new bound or a new call to the step) clears the set before
the walk, so every proof that rests on weaker hypotheses is redone.

The set is recorded only from the plain decision over all checks, not
from a property-first or phased decision whose statuses cover a subset,
not from a partial walk, and not while the chain order is deferred. A
check held under the abstract division or floating-point encoding holds
exactly, since those abstractions only add models. The new entry bounds
are still checked on the back edge of the next walk, as before.

## Measurements

Sequential k-induction (`--incremental-bmc --k-induction`), 60 s, the 30
profiled tasks of eca-false, combinations-false and hardware-false. No
verdict changed (one FALSE, 29 timeouts in both builds). The change fires
on 8 tasks; the step solving time of each retry after the first:

| task | base (s) | head (s) |
|------|----------|----------|
| Problem05_label39 | 11.3, 6.8 | 4.6, 6.9 |
| Problem05_label41+token_ring.05.cil-1 | 7.7, 13.2 | 4.5, 6.6 |
| Problem05_label44+token_ring.11.cil-2 | 10.7 | 5.6, 5.8 |
| Problem06_label24 | 13.4 | 6.5, 6.6 |
| Problem06_label27 | 19.5 | 8.6 |
| pals_lcr (3 tasks) | 0.01 to 0.05 | same |

Problem06_label24 run directly with the binary: the second walk has 11
checks instead of 43 and the round solves in 5.4 s instead of 12.5 s;
the step reaches bound three within the 60 s, which main does not. The
pals_lcr steps are cheap either way. On the hardware tasks the step never
retries at one bound, so nothing changes. Instruction counts over the 60 s
runs differ by noise only, since every task but one runs to the limit.

`32_floppy.c.ll` and `27_exStbFb.c.ll` run plain incremental BMC, which
never enters this code: 235.18 G and 235.17 G instructions, 2.998 G and
3.002 G, both FAILED as before.

The 24 ECA unreach-call TRUE tasks sampled (Problem01 to Problem19) are
proved without an inductive step walk in both builds, so the change does
not reach them.

## Tests

`kinduction_preserved_candidates_safe.c` and `_false.c`, at -m32 and -m64,
take the retry at bound two: the step keeps its one proved candidate and
proposes an entry bound on `value`. In the safe twin the next walk refutes
that bound, which clears the kept proof (the program is safe; native runs
for 0 to 300 iterations never reach the error, and no proof exists up to
bound five, as on main). The false twin fails at bound four as on main;
a native run with four iterations reaches the error. Of the k-induction
regression tests scanned, `remainder_global_false.c` and
`remainder_global_conditional_false.c` also take the new path and keep
their verdicts.

## Other candidates

- `src/driver/main.cpp` (entry-global retry): each retry walks the whole
  step again only to add header assumptions (3 s per round on the ECA
  tasks). Adding the bounds to a retained checkpoint of the walk would
  remove the walk; exact, but needs checkpoint support for header
  hypotheses.
- `src/solver/solver.cpp` (checkIndividually): the 32 candidate checks are
  queried one by one; when all hold, one disjunction is a single UNSAT
  query (about 4 s instead of 12 s on Problem06_label24). Exact, but in the
  solver's query strategy.
- Resumed steps at a larger bound query every candidate check of the first
  walk again (production_cell: 1,583 step queries in 60 s, each under a
  millisecond); the old checks' terms are unchanged. Small gain.
- The base walk's cost per iteration grows with depth on Problem06_label24
  (0.5 s per iteration at bound three, 2.2 s at bound seven), mostly in
  `Encoder::assuming` and `Encoder::learn` over the growing facts; no exact
  saving found there yet.

Follow-up issues: none
