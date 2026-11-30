# Choice equality after the range-budget merge

Merge main a3f60054, including #604, into #616. Reset knownItes and knownSItes
only at depth zero beside decisionBudget. Boolean recursion must not grant
each comparison another unsigned and signed 32-Ite budget. Remove the redundant
depth-64 check: the total 64-call budget already prevents reaching it. Simplify
the validated-choice condition and the Boolean tails after short-circuiting.

Add a signed-range regression with twelve distinct choice chains under one
Boolean guard. Its known-fact query count stays below the bounded threshold.
Temporarily restoring per-recursive-call resets makes that assertion fail;
restoring the fix passes. The full Vereda run has zero failures across 1,057
entries with the existing lib_sprintf_overflow skip in 34.24 seconds. The
934-entry imported sample has zero failures in 27.48 seconds. After the
negative-control experiment, rebuild and rerun the three focused tests; all pass.

## ECA measurements against main with #604

Use the same eca10.txt tasks, LLVM 23.1.6 and camada 0.26, three paired runs,
300 CPU seconds and 6 GiB, five pairs on cores 40-49. Compare main a3f60054
against implementation 6bbbd439, which includes the shared-budget fix.
Both builds answer all ten tasks correctly on every run. Sum of per-task
median CPU times: 892.20 to 816.38 seconds (-8.5%). The earlier measurements
against b10cbdbe remain historical and do not measure the interaction with #604.

| task | base CPU s | head CPU s | base MB | head MB | base | head |
|---|---|---|---|---|---|---|
| eca-rers2012/Problem06_label00.yml | 63.08 (55.01-64.08) | 69.74 (61.46-69.84) | 652.82 (644.99-653.04) | 657.66 (651.77-668.43) | FALSE_REACH | FALSE_REACH |
| eca-rers2012/Problem05_label13.yml | 113.58 (107.45-115.29) | 113.30 (107.45-115.84) | 715.12 (713.98-716.96) | 714.62 (714.10-716.96) | FALSE_REACH | FALSE_REACH |
| eca-rers2012/Problem06_label37.yml | 52.34 (48.75-53.24) | 52.09 (50.69-54.46) | 680.20 (679.70-680.65) | 678.13 (654.10-703.98) | FALSE_REACH | FALSE_REACH |
| eca-rers2012/Problem18_label03.yml | 82.18 (80.55-86.49) | 81.53 (81.05-86.46) | 495.85 (495.76-508.11) | 485.26 (467.73-503.03) | FALSE_REACH | FALSE_REACH |
| eca-rers2012/Problem04_label32.yml | 107.94 (105.04-111.76) | 106.07 (104.54-111.25) | 699.12 (695.89-712.23) | 705.89 (703.69-708.34) | FALSE_REACH | FALSE_REACH |
| eca-rers2012/Problem06_label12.yml | 67.38 (60.59-67.86) | 50.27 (46.26-52.77) | 581.48 (581.41-581.78) | 677.96 (676.05-683.58) | FALSE_REACH | FALSE_REACH |
| eca-rers2012/Problem04_label09.yml | 103.40 (95.99-104.23) | 101.62 (94.45-102.09) | 698.04 (686.78-702.01) | 712.56 (706.79-714.93) | FALSE_REACH | FALSE_REACH |
| eca-rers2012/Problem16_label43.yml | 184.61 (171.08-186.19) | 128.98 (125.49-138.19) | 627.15 (610.61-639.10) | 615.13 (614.17-621.45) | FALSE_REACH | FALSE_REACH |
| eca-rers2012/Problem06_label58.yml | 51.92 (51.67-52.14) | 49.16 (48.44-49.29) | 667.02 (659.81-679.36) | 671.33 (643.70-672.74) | FALSE_REACH | FALSE_REACH |
| eca-rers2012/Problem18_label45.yml | 65.77 (65.18-71.28) | 63.62 (62.67-71.03) | 490.37 (489.86-492.92) | 511.76 (496.43-519.19) | FALSE_REACH | FALSE_REACH |

Problem06_label00 is slower in the broad run. An isolated five-run repeat on
one pair confirms it: main 49.93 s (48.83-51.41), branch 55.96 s (54.29-58.31),
+12.1%, with FALSE_REACH on every run of both. The ranges do not overlap.
Problem06_label12 improves 25.4%, Problem16_label43 improves 30.1%, and
Problem06_label58 improves 5.3% in the broad comparison. These results establish
an aggregate gain on this sample, not an absence of regressions. In particular,
the equality-learning risk documented in the prior entry remains: the rewrite
removes a direct equality fact, and this measurement does not isolate whether
that or the changed solver formula causes Problem06_label00's slowdown.

## Minor review follow-up

Measure the known-fact callback count in the shared-budget regression: it is
77, so the suggested 32 + 12 bound is too tight. The test asks for fewer than
4 * 32 queries: room for the walk's repeated queries, far below the hundreds a
fresh budget for each of the 12 chains would take.

## Boolean path facts in recursive decisions (#620)

With #610 on main, a path also knows Boolean values (KnownBool). Terms::decide
and decided now take that callback and consult it at every node of a Boolean
decision before expanding it, so b && x < 5 is decided where the path knows b
and the bounds settle x < 5. Terms::assumed passes it to the comparisons it
decides and to the index equality of a read past a store, which #616's
rewrite turns into a Boolean formula over the choice guards: a read whose
index chain the path's guards settle now folds to the stored value. Encoder
gives the callback only for Boolean values, as #610 does, so data terms stay
the same on every path. Nothing is cached across calls: each answer comes from
the callbacks of the call.

Unit tests (tests/ite_chain_eq.cpp) decide known true and false leaves under
and, or and a Boolean ite next to comparisons the bounds settle, opposite
facts one call after the other, and the read past a store; removing either the
leaf lookup or the store-read callback fails them. The Vereda suite (1,066)
and the imported sample (934) pass on top of main 1439ead1.

Follow-up issues: #620 (fixed here).
