# Entry signs computed once per function

Recorded 2026-12-17.

Issue #1716 noted that `ranking()` built `EntrySigns` afresh for every loop it
tried. The constructor audits every store in the module and runs a fixpoint
over every integer instruction of the function, so a function with n ranked
loops paid n whole-function passes. The result depends only on the function,
its dominator tree and the fixed `total` audit, none of which change while
one `RankingAnalysis` lives: the termination prover hands the callback a
fresh-analysis flag whenever it builds new CFG analyses, and the callback
must not change the IR. `RankingAnalysis` now keeps the `EntrySigns` the
first loop builds, as it already kept `totalFunction` and the transition
analysis; each loop still runs its own `constrain`, including the per-loop
entry-range pass from #2024, which depends on the loop and its inputs.

Verdicts cannot change: the cached object is the same value the per-loop
construction produced, and `constrain` is `const`.

To see where the time went, a build printed each `EntrySigns` construction
and its time, with an environment switch that dropped the cache before each
loop (main's behaviour). Runs were 60 s each.

| Input | Loops reaching `EntrySigns` | Build time, per loop | Build time, cached |
|---|---|---|---|
| 30 random tasks from the three Termination sets | 0 to 3 per task | at most 0.1 ms per task | the same |
| 15 largest tasks with `termination.prp` (drivers, psyco, seq-mthreaded) | 0 | 0 | 0 |
| synthetic `main` with 300 ranked loops | 300 | 0.399 s (wall 1.84 s) | 0.001 s (wall 1.38 s) |

On SV-COMP tasks the cost is negligible: the large driver mains never reach
`EntrySigns` (ranking declines them earlier), and the Termination tasks rank
at most a few loops per function. The quadratic term is real, as the
synthetic case shows, so the cache stays; it gains no tasks and changes no
verdict in the sample.

Follow-up issues: none
