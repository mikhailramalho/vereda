# Let the base case advance during k-induction

Issue #1196 concerns the delay between two base bounds when the intervening inductive step is expensive. The product experiment on 12 December exposed that delay. This change keeps the existing product abstraction and the existing sequential schedule. The new `--k-induction-parallel` implies `--k-induction` and also works alongside it. The Python driver already forwards it.

## Which bound has been proved?

The first open base bound establishes the prefix for the first step. At this point the driver forks if another bound is possible. The child extends that prefix while the parent runs the step. Fork gives each worker its own mutable LLVM and solver state, term caches, walk checkpoints and driver globals, while letting them share the cost of IR preparation and the first base walk. Neither solver has to translate its terms for the other. The parent starts its socket reader only after the fork.

For each further open bound the base sends the actual bound, the finite-cut flag, completed loop headers and the candidate results used when retiring loops. The reader queues these records in order even if the solver is busy. The step consumes one record per round, so skipped bounds, capped step depths, loop retirement, and the final finite-bound retry use the same evidence as in the sequential loop. The step never extrapolates from an earlier base result. The first prefix suffices for the optional early rejection of extra recurrence candidates. The step still checks initiation before using new hypotheses.

A base violation or complete unwinding can win while the step is solving. The reader grants the child exclusive access to the result and witness, waits for it and propagates its exit code. An inconclusive base exit waits behind previously completed bounds. A winning induction proof stops and reaps the base. For witnesses, each base record carries the satisfiability result for each loop header guard. The base queries these guards on its existing solver with push/pop and the same division constraints used by the witness writer. The step uses those results when selecting source invariants. It does not rebuild or solve the base prefix again. A failed step never produces a violation witness.

Both workers remain in the caller's timeout group. On Linux the child also requests termination if the parent dies. Each gets half a finite address-space budget after the fork. No fixed split can preserve every sequential workload that uses nearly all of 4 GiB in either worker while bounding their combined address-space allowance to 4 GiB. Equal shares retain the aggregate limit without selecting an algorithm by elapsed time. Asymmetric workloads can lose answers because of this division. The reported final peak sums the two process RSS high-water marks. This is conservative because shared pages can count twice and the two maxima can occur at different times.

## Regression cases

The nonlinear regression starts five increments below a factor of a semiprime. The step has to solve a symbolic remainder constraint from an arbitrary header. The base reaches the factor on the sixth visit. With steps of two it reports FALSE_REACH at bound 7. The parity twins respectively preserve evenness and break it after reaching six. The safe twin proves at bound 1. The unsafe twin fails at bound 5 and remains UNKNOWN if capped at 3. Both widths give the same results. The regression suite runs the expensive case in parallel only. A separate timed run exercises its sequential behavior.

On the synthetic factor case both widths timed out after 60 s in the first sequential step. The parallel runs wrote a violation witness matching plain base search after excluding UUID and creation time. The existing loop retirement test still proved at 201 with the same nonempty correctness witness. With a 2 GiB address-space limit, both live processes showed a 1 GiB soft limit, and neither survived a group timeout.

## Expanded comparison

One task is a YAML file paired with one property. I used every unreach-call and no-overflow entry in nla-digbench (29 and 55), loop-invgen (29 and 16) and loop-lit (32 and 19). For nla-digbench-scaling, I sorted the YAML paths, kept the properties in file order and filtered to those same two property names. Applying `random.Random(1196).sample(entries, 100)` to the 889 pairs selected 47 unreach-call and 53 no-overflow tasks. All three modes used these same 280 tasks. The sample included sqrt1-ll_valuebound2 but missed prod4br-ll_valuebound5. I ran the latter's unreach-call property separately in all modes and excluded it from all aggregates.

The regular binary was built at de54bbfea with the parallel patch. Each run used the YAML input and data model, LLVM 23 clang, the property file, `--incremental-bmc --k-induction` and a separate witness path. Two tasks ran at a time, each pinned to its own pair of cores, with a 60 s wall limit including the front end. The first comparison interleaved sequential and parallel invocations. The exact-product parallel trial followed them. No CTest runs overlapped these measurements.

In each table, verdict counts are TRUE / FALSE / timeout. Time and memory pairs follow the column order. Wall and CPU are sums in seconds over tasks answered definitively by both modes in that table. CPU includes user and system time of reaped children. Peak is the largest per-task verifier RSS in MiB across all runs in that row. Completed runs use the driver report. For timeouts, the controller sampled the verifier processes' summed RSS high-water marks every 100 ms, so the final fraction of a second can be missed. Peaks exclude clang and the Python front end.

### Sequential versus parallel with product abstraction

| Suite | Tasks | Sequential | Parallel | Common | Wall (s) | CPU (s) | Peak (MiB) |
|---|---:|---:|---:|---:|---:|---:|---:|
| nla-digbench | 84 | 18 / 27 / 39 | 19 / 27 / 38 | 45 | 160.15 / 58.12 | 158.69 / 66.66 | 4235 / 4233 |
| loop-invgen | 45 | 43 / 1 / 1 | 43 / 1 / 1 | 44 | 70.81 / 74.33 | 70.43 / 131.04 | 1298 / 1286 |
| loop-lit | 51 | 43 / 0 / 8 | 43 / 0 / 8 | 43 | 10.61 / 9.36 | 10.32 / 9.51 | 990 / 1006 |
| nla-digbench-scaling | 100 | 68 / 16 / 16 | 69 / 16 / 15 | 84 | 377.91 / 278.03 | 367.52 / 298.32 | 1162 / 1283 |
| Total | 280 | 172 / 44 / 64 | 174 / 44 / 62 | 216 | 619.48 / 419.85 | 606.96 / 505.54 | 4235 / 4233 |

Exactly two verdicts changed. Both went from timeout to TRUE through complete base unwinding.

- `nla-digbench/ps6-ll` unreach-call finished at bound 511 in 11.44 s. Sequential was solving step 127 at the deadline.
- `nla-digbench-scaling/freire2_valuebound100` no-overflow finished at bound 7 in 6.78 s. Sequential was solving step 3 at the deadline.

On common answers, parallel saved 199.63 s wall and 101.42 s CPU overall. The largest wall savings were on ps5-ll unreach-call (42.37 to 4.51 s) and fermat2-ll_valuebound50 no-overflow (53.67 to 15.86 s). On loop-invgen it cost an additional 60.61 s CPU and 3.52 s wall without gaining a verdict. The two peaks came from ps2-ll no-overflow, which timed out. Among completed runs the highest driver reports were 722 and 750 MiB.

### Parallel with abstract versus exact products

The trial uses a separate build with only the conditional call to `abstractProducts()` removed from the induction step, as in the [earlier exact-product experiment](2026-12-12-exact-products-in-induction.md). The base, division and floating-point handling, scheduling and proof conditions are unchanged. Both columns use `--k-induction-parallel`.

| Suite | Tasks | Abstract | Exact | Common | Wall (s) | CPU (s) | Peak (MiB) |
|---|---:|---:|---:|---:|---:|---:|---:|
| nla-digbench | 84 | 19 / 27 / 38 | 19 / 27 / 38 | 46 | 69.57 / 68.16 | 89.10 / 85.42 | 4233 / 4210 |
| loop-invgen | 45 | 43 / 1 / 1 | 43 / 1 / 1 | 44 | 74.33 / 68.40 | 131.04 / 126.51 | 1286 / 1294 |
| loop-lit | 51 | 43 / 0 / 8 | 43 / 0 / 8 | 43 | 9.36 / 8.80 | 9.51 / 7.91 | 1006 / 1003 |
| nla-digbench-scaling | 100 | 69 / 16 / 15 | 69 / 16 / 15 | 85 | 284.82 / 276.31 | 311.04 / 433.98 | 1283 / 1551 |
| Total | 280 | 174 / 44 / 62 | 174 / 44 / 62 | 218 | 438.07 / 421.68 | 540.69 / 653.82 | 4233 / 4210 |

No verdict changed between the parallel variants. All definite results in all three modes agreed with the YAML expectations. The second comparison includes the two additional proofs, which explains the different totals for the same abstract parallel runs. The exact-product peak was again on ps2-ll no-overflow. The highest completed exact run used 835 MiB.

**Parallel execution recovered both unreach-call proofs lost in the earlier sequential exact-product experiment and kept ps6-ll.** Complete base unwinding proved prod4br-ll_valuebound5 at bound 5 in 0.824 s, sqrt1-ll_valuebound2 at bound 3 in 0.248 s and ps6-ll at bound 511 in 12.577 s. On prod4br the log shows the base finishing while the first step was still solving. The ps6-ll no-overflow proof also held. The original ps2 no-overflow bug remained FALSE_OVERFLOW in all modes, taking 7.68 s sequentially, 7.15 s in parallel and 7.27 s with exact products in parallel.

Exact products took 16.39 s less wall time but 113.13 s more CPU on common answers. The extra CPU was concentrated in the scaling sample. Even within that sample the wall-time effects varied. On unreach-call, prod4br-ll_valuebound50 went from 51.70 to 38.32 s and lcm1_valuebound5 from 39.27 to 52.42 s. These are single local observations. The trial provides no verdict gain over parallel induction with the existing abstraction, and the production code retains it.

## Independent review fixes

The base continues after an incomplete walk. Each bound record carries the incomplete status, so a later concrete violation still wins while an induction proof using incomplete evidence becomes UNKNOWN. The new incomplete-string regression fails at i = 5 in both modes and widths. The native ASan/UBSan run also reaches that assertion.

The driver flushes C stdio before forking. SMT dumps on stdout require a dump directory in parallel mode. Base-only peak reports identify their scope, and the final peak still includes both processes. When the base disappears, completed records remain available to the active and queued steps. Exhausting them without a proof gives UNKNOWN.

On kinduction_finished_safe at both widths, the sequential run performs nine base walks. Parallel performs ten, including speculative base progress, and no replay. The correctness witness is identical apart from UUID and time.

The imported suites were re-marked and then checked through the regression runner with a 60 s per-test limit. Of 77 parallel imports, 55 now pass as CORE and 22 remain skipped (19 FUTURE and three KNOWNBUG). The 302 sequential imports give 224 passes and 78 skips. The three Unix combination probes pass as CORE after translating the ESBMC-only rejection expectations to the assertion failure that Vereda checks. The importer maps all-witnesses to multi-property and recognizes the parallel flag. Unsupported prerequisites remain recorded. In total 58 fixtures were promoted to CORE. The runner's mark helper also removed redundant verdict annotations from existing CORE fixtures.

Both vereda label halves passed all 2,615 entries after the fixes, with five skips each. The halves took 207.01 s and 215.36 s. The regression probe uses the review program with symbolic string length, and at both widths both modes return FAILED after the incomplete library call. Native execution with address and undefined-behavior sanitizers reaches the same assertion.

The affected benchmark rerun covered all 84 nla-digbench properties and the 82 sampled scaling properties with an existing witness file. All 166 parallel verdicts matched the previous run, giving 88 TRUE, 40 FALSE and 38 timeouts. All 88 correctness witnesses matched after excluding UUID and time. Fifteen violation witnesses also matched. The remaining divbin violation witness used different nondeterministic inputs and a different error path, with the same FALSE result. The initial rerun overlapped CTest, so the earlier performance tables remain the timing comparison.

A direct stdout SMT-dump probe returns option error 6 with the required dump-directory diagnostic. Killing the base while the factor step was solving left the step alive until the external three-second deadline, with no immediate worker-loss error. Its completed bound records remained available.

Follow-up issues: #1363 (the extra CPU cost of exact products on scaling tasks).
