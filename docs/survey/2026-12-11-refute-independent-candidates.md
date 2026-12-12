# Refuting independent candidates on one step solver (#1304)

Recorded 2026-12-11.

After #1239 (`docs/survey/2026-12-09-batch-candidate-drop.md`), the inductive
step dropped every candidate whose check was true in the model of the first
failing candidate check. That collapsed refutations of dependent candidates
to a single walk, but independent wrong candidates—whose refuting models leave
each other satisfied—still took one full walk and solver rebuild each. Solving
all remaining checks with `decide(..., all=true)` avoided those walks, but its
joined disjunction over the holding candidates made the dependent case twice as
slow.

## The change

When `abstractInner` is empty and the exact step solve returns `Violated` on a
candidate check, `solver::refuteRemaining` queries every still-unchecked
candidate check individually on the same incremental solver with
`checkSatAssuming({expr})`, reusing `bv-cnf-scope=permanent` clauses and
skipping any check already marked `Holds` or `Fails` (or sharing a `violated`
term with an already-decided check). Each `SAT` answer sweeps the remaining
unchecked candidate checks in that model, marking every violated one `Fails`,
so clusters of dependent candidates still take one query per cluster. `UNSAT`
marks the check `Holds`; `UNKNOWN` leaves it untouched. Non-candidate checks
(properties and unwinding assertions) are not queried, and no disjunction over
holding candidates is constructed. When abstract divisions or floating-point
operations are active, the extra refutation runs only on the exact solve inside
the constrained `push`/`pop` scope, not on the discarded abstract pre-pass.

A review asked whether the abstraction flags (`hasAbstractDivisions`,
`hasAbstractFloatingPoint`) could still be empty before the first step solve,
since they fill as divisions and floating-point operations are converted for
the solver: an abstract model would then pass for exact and drop candidates
that only the abstraction violates. They cannot: `Terms` builds the solver's
term (and records its abstraction) when the walk creates a node, and `decide`
builds no new division or floating-point term. An instrumented build that
compared the flags before and after the first solve found no difference on
the Vereda suite and on the 584 imported tests run with `--k-induction`. The
flags are still read after the first solve, as before this change, so batch
refutation runs on the first model only when no abstraction was used and
otherwise only in the exact re-solve. `kinduction_independent_drop_abstract_safe.c`
covers a candidate the abstract remainder violates and the exact step keeps,
and `kinduction_independent_drop_dependent_false.c` a candidate that holds in
its single query only under a candidate refuted in the same round: it
survives that round, falls in the next without the other's hypothesis, and
the program still ends FAILED.

## Why the result is the same

The soundness argument from `2026-12-09-batch-candidate-drop.md` carries over
unchanged:

1. Hypotheses only strengthen arrival guards, so any model of the step under
   candidate list S is also a model under every subset S' of S.
2. Each `checkSatAssuming({c_i})` runs under the exact same step constraints
   and candidate list S without permanently asserting `c_i`. Every candidate
   marked `Fails` has a genuine `SAT` model of S violating it (either its own
   `checkSatAssuming` answer or a model sweep from another candidate's `SAT`
   answer). An `UNKNOWN` answer never drops a candidate.
3. No member of the greatest inductive subset G is ever satisfiable under
   S >= G, so dropping all refuted candidates keeps the remaining list a
   superset of G.

As before, batch refutation is disabled once `abstractInner` is non-empty,
because later inner-loop refinements can keep a candidate that an unrefined
transition refutes. When a property check fails before any candidate check,
`refuteRemaining` is not called.

## Numbers

Measured on cores `0-9` (`taskset -c 0-9`), median of 3 runs, with
`--k-induction --max-k-step 2` on three probes (each two sequential loops of F
counters with wrong `[0,4)` ranges from a non-stopping `__VERIFIER_assert`,
followed by a conjunction property so all 2F wrong ranges are refuted before
the property fails; verdict UNKNOWN at bound 2 and 2F dropped candidates in
every run):

- `p`: dependent counters incremented together (tied by equality candidates;
  after #1305, F - 1 holding equality candidates per loop).
- `q`: independent counters, each under its own `if (__VERIFIER_nondet_uint())`.
- `q_excl`: independent counters under mutually exclusive `switch` cases, so no
  single model can refute two candidates in the same loop.

| probe | F | step walks before | after | wall before | after | peak before | after |
|---|---|---|---|---|---|---|---|
| p | 8 | 7 | 7 | 0.185 s | 0.192 s | 38 MB | 39 MB |
| p | 16 | 7 | 7 | 0.235 s | 0.255 s | 40 MB | 41 MB |
| p | 32 | 7 | 7 | 0.401 s | 0.478 s | 42 MB | 42 MB |
| q | 8 | 20 | 6 | 0.255 s | 0.208 s | 43 MB | 43 MB |
| q | 16 | 36 | 6 | 0.446 s | 0.284 s | 46 MB | 45 MB |
| q | 32 | 68 | 6 | 1.049 s | 0.461 s | 53 MB | 51 MB |
| q_excl | 8 | 20 | 6 | 0.311 s | 0.219 s | 45 MB | 44 MB |
| q_excl | 16 | 36 | 6 | 0.825 s | 0.349 s | 56 MB | 55 MB |
| q_excl | 32 | 68 | 6 | 4.747 s | 0.884 s | 93 MB | 94 MB |

On `q` at F = 32, step walks fall from 68 to 6 and wall time from 1.049 s to
0.461 s (2.3x faster); on `q_excl` at F = 32, step walks fall from 68 to 6 and
wall time from 4.747 s to 0.884 s (5.4x faster). On `p` at F = 32, walks remain
7 and peak memory is unchanged (42 MB); wall time increases by 0.077 s (0.401 s
to 0.478 s) from checking the 31 holding equality candidates per loop
individually on the two failing walks, avoiding the 2x slowdown of a joined
disjunction.

## Tests

- `tests/solver_verdicts.cpp`: unit test for `solver::refuteRemaining` covering
  independent mutually exclusive checks, model sweeping of dependent checks,
  holding checks, duplicate terms, constant-false checks, `SIZE_MAX` entries,
  and `UNKNOWN` handling.
- `tests/vereda/kinduction_independent_drop_false.c`: three counters in
  mutually exclusive branches with wrong ranges, all dropped in one step walk,
  then `VERIFICATION FAILED`.
- `tests/vereda/kinduction_independent_drop_safe.c`: three independent wrong
  ranges dropped in one step walk while two tied counters keep their holding
  equality candidate and prove `VERIFICATION SUCCESSFUL`.
