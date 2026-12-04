# Dropping the second walk

Recorded 2026-12-04.

`2026-11-27-fresh-solver-per-phase.md` made each solving phase start on a
renewed solver instance where the backend supports camada's
`SMTSolver::renew()`, which camada 0.26 did only for Bitwuzla. With Z3 and
cvc5 the default mode still walked the program a second time for its second
query (the unwinding assertions after the assertions held, or the checks left
under `--multi-property`), and kept the IR module alive until solving ended
in case it did (#389).

## Every backend renews in camada 0.27

Vereda pins camada 0.27 (`cmake/Dependencies.cmake`, archive SHA-256
`2322aa2f...`), built with Bitwuzla, Z3 and cvc5, the three backends
`--solver` offers. Its headers override `renewSupport()` to return true and
implement `renewImpl()` in `bitwuzlasolver.h`, `z3solver.h` and
`cvc5solver.h`. A small program linked against that archive confirmed it at
run time: for each backend it asserts `x == 1`, checks, renews, asserts
`x == 2` and checks again. All three report `supports(Renew)` true and
answer sat after the renewal, so the renewal dropped the first assertion:

```
bitwuzla: Bitwuzla v0.11.1 supports(Renew)=1 first=sat afterRenew=sat
z3: Z3 v5.4.0 supports(Renew)=1 first=sat afterRenew=sat
cvc5: CVC5 v1.4.2 supports(Renew)=1 first=sat afterRenew=sat
```

So with 0.27 `canRenew` was already true for every backend, `mayRewalk` always
false, and the second walk dead code.

## The change

`decideNonIncremental` no longer takes a callback that supplies fresh terms
and checks. Before each query after the first it renews the solver of the
terms it was given, and its `violated` callback takes a check and a model, as
`decide`'s does, so the driver passes both the same function. The driver loses
`canRenew`, `mayRewalk` and the second walk with its `BMCState`; it releases
the trace's intern tables and the module after the walk whenever the walk
cannot resume, and renews outside `--incremental-solver` (under incremental
BMC still only with `--fresh-solver`). `solverUsed` stays: a bound too small
after a non-incremental solve still renews, or drops the state, so that the
walk's queries for the next bound do not see the last phase's query.

## Measurements

This removes dead code, so no verdict, time or memory should change. The
checks made, on the host (not the box, so no timing claims):

The Vereda suite (`ctest -L vereda`) passes, 1516 tests, one KNOWNBUG skipped,
`solver_verdicts` and `solver_aborts` included. The imported ESBMC suites that
pick a solver (`esbmc-{z3,cvc,bitwuzla,incremental-smt,smtlib,nonz3}`) pass,
191 tests, 116 of them skipped as KNOWNBUG or FUTURE; 15 of those that run
pass `--solver z3` or `--solver cvc5`.

33 Vereda tests (the `--multi-property` ones, loop tests in the default mode,
and tests that expect a failure) ran with each of `--solver bitwuzla`, `z3`
and `cvc5`, with main's binary and this one: the exit code, verdict and
`Properties:` line agree in all 99 pairs (one cvc5 run times out at 120 s in
both).

A build that printed each renewal inside `decideNonIncremental` showed the
renewal happen on every backend for the two kinds of later query: under
`--multi-property`, a program whose two assertions no single model violates
(two renewals, two failures, one check holds); in the default mode, an
assertion that holds followed by a loop's unwinding assertion (one renewal,
the unwinding assertion fails). Main's binary gives the same verdicts.

Peak resident memory with Bitwuzla, main's binary then this one, one run each:
`fmod_nondet` 81 and 80 MB, `lib_glob` 272 and 282 MB, `lib_strdup_long` 57
and 56 MB, within run-to-run noise. Main never walked twice with camada 0.27
either, so the module was already freed before solving.
