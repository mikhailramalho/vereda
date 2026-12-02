# #596's path facts on ECA, measured against their base

Recorded 2026-12-01. The rules of `investigate/596-branch-facts` (see
2026-11-30-decided-branch-comparisons.md), as branch `exp/596-rules-128`:
path facts from longer assumption chains (128 literals), choice guards
learned from bounds that exclude a constant arm, excluded values kept when
equality facts intersect, bounds admitted by finite constant alternatives,
and small-interval equalities recovered from Boolean exclusions. The walker
does not apply path facts to every branch condition: that cost time on
small tasks, so `path_facts_late_branch` is KNOWNBUG.

## ECA

All 1,263 ECA tasks (unreach-call, sv-benchmarks f3feef51), BenchExec 3.37,
60 s CPU, 4 GB, 60 runs at once on one machine (two Xeon E5-2698 v4, 2.2 GHz,
40 cores with two threads each). Each binary is its branch as built, and base
is main at f522f396, where both experiments start.

| binary | correct (all FALSE) | timeout | CPU |
| --- | ---: | ---: | ---: |
| base | 157 | 1,106 | 19.6 h |
| literal budget 128 alone | 158 | 1,105 | 19.7 h |
| the rules and the budget | 170 | 1,093 | 19.3 h |

Against base, the rules gain 25 tasks (Problem17 12, Problem13 11, Problem06
and Problem12 one each) and lose 12 (Problem17 4, Problem18 3, Problem13 2,
Problem03, Problem06 and Problem11 one each), all between a verdict and the
time limit; on the 145 tasks both solve, CPU falls from 2,841 to 2,482 s
(−13%). The budget alone gains 9 and loses 8, with the same CPU.

The machine's slow, shared cores leave more ECA tasks at the limit than CI's
runners do (its ECA runs solved 291 to 296 on 2026-11-30), so these counts
compare the three binaries with each other only. In CI's two runs of
2026-11-30 (ECA, ControlFlow, Heap, Loops, Arrays), the rules beat the budget
alone by 14 tasks gained and 6 lost, also on ECA (Problem04, Problem16) and
nla-digbench-scaling.
