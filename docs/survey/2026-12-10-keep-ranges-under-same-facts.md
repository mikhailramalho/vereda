# Keep range walks' results while a path's facts stay the same (#1258)

## What was slow

#1263 stopped range walks under a path's facts after 256 terms, and past
that a term takes its range as on every path. So `range_walk_budget_safe.c`
(a bound on the first of 400 terms of a sum) lost its fold: the final
`s > 403` reached the solver. The cost grows fast with the sum's length:

| N    | checks | solve time |
|------|--------|------------|
| 400  | 1      | 5.7 s      |
| 800  | 1      | 22.0 s     |
| 1600 | 1      | 161.7 s    |

## Why

`Encoder::assuming` folds each branch condition by `Terms::assuming`, which
cleared the ranges found under the path's facts at every call. Every
iteration's `s == 12345` had found the range of its `s` under the same
facts (the branch folds, so nothing is learned and the facts' trie stays the
same), but the next query threw it away and walked the sum again from the
top, so the last one hit the budget before the fact `s <= 3` at the bottom.

## The fix

`Terms::assuming` takes `keep`, and `Encoder::assuming` passes it when its
facts are the snapshot of its last call (`assumedFacts.same(facts)`, which
already guards `assumedCache`) and no query has cleared the scratch since
(`Terms::scratchClears`, bumped by `clearScratch`). The ranges found there
hold under those facts, so each query on the sum walks one new step, and
the walk never reaches the budget. The budget and what it does when hit are
unchanged; a query under other facts, or after any other range query, starts
afresh as before.

## Numbers

Same cores, base (main at 4e10a8a4) against this change, verdicts the same.

| task                                         | base                        | new                       |
|----------------------------------------------|-----------------------------|---------------------------|
| probe N = 400                                | 1 check, 5.97 s, 93 MB      | 0 checks, 0.15 s, 44 MB   |
| probe N = 800                                | 1 check, 22.3 s, 141 MB     | 0 checks, 0.17 s, 45 MB   |
| probe N = 1600                               | 1 check, 162 s, 217 MB      | 0 checks, 0.22 s, 47 MB   |
| #1233's probe, N = 2000                      | walk 2.60 s, 48 MB          | walk 2.54 s, 48 MB        |
| trex01-2.i, k-induction to bound 200         | walk 29.1 s, total 125 s, 2.38 GB | walk 18.3 s, total 85 s, 2.38 GB |
| 32_floppy.c.ll, two runs                     | walk 7.0 / 4.7 s, total 170 / 181 s, 1.79 / 1.75 GB | walk 4.2 / 4.9 s, total 181 / 177 s, 1.78 / 1.77 GB |
| 27_exStbFb.c.ll                              | walk 4.9 s, total 119 s, 820 MB | walk 2.9 s, total 73 s, 819 MB |

Checks and symbols per bound are the same before and after on trex01 and
both trackers. The solve times swing by tens of seconds between runs on the
loaded machine (floppy's totals cross over between its two runs, with the
cores swapped), and floppy's SMT dump is byte for byte the same before and
after. #1233's probe learns `s != 12345` every iteration, so its
facts change and nothing is kept: it is as before.

## Tests

`range_walk_budget_safe.c` now also expects 0 checks; the existing
`range_walk_budget_false.c` (bound 402, violated) still fails. Both run
natively under ASan and UBSan with the expected outcome. The whole Vereda
suite (3,715 tests) passes.

Follow-up issues: ranges are kept only while the facts are the same trie.
A path that learns a fact each iteration (#1233's probe) still walks to the
budget, though a range found under fewer facts of the same path still holds
after a learn; keeping them across learns needs the encoder to know that the
facts only grew since (no join or switch of path in between).
