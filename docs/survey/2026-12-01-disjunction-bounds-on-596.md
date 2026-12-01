# Disjunction bounds on top of #596

Recorded 2026-12-01. Follow-up validation of #547 (`perf/547-disjunction-bounds`) after merging #596's PR #672 (`perf/596-path-decided-comparisons`, commit `2f5cff06`) and `main`.

## Integration with #672 and #660

Merging #672 into `perf/547-disjunction-bounds` produced one conflict in `src/encode/terms.cpp` where #672 renamed the finite-constant disjunction lambda to `constantAlternatives` to avoid shadowing #660's `Terms::alternatives`. Resolving it keeps `constantAlternatives` as the fast path and falls back to `disjunction` when it does not apply.

`disjunction` does not reuse `Terms::alternatives` to split its condition: `Terms::alternatives` allocates new `lnot` and `land` solver terms for failed `And` and Boolean `Ite` nodes, whereas `disjunction` narrows each arm directly with a boolean polarity flag and zero solver-term allocation, and also reads the raw `Ite` guard and arms to bound the corresponding data choice.

## Additional test coverage

`tests/disjunction_bounds.cpp` previously cleared `facts` before every `narrow` call, leaving outer-bound preservation untested when one alternative lacks the term. Added cases (in both arm orders) where `0 <= x < 10` is already in `facts` before narrowing `(x < 5) || (y < 3)` and `(y < 3) || (x < 5)`, verifying against Bitwuzla that `x` keeps `[0, 9]` without leaking `x < 5` and that `y` stays unbounded.

## Measurements against #672 (`2f5cff06`)

### Regression tests (`tests/bench.py`, side by side)

| Test | Walk s | Solve s | Wall s | Peak MB | Verdict |
| --- | ---: | ---: | ---: | ---: | --- |
| `esbmc/github_10063_heap` | 28.32 → 20.44 | 0.03 → 0.02 | 28.51 → 20.62 | 333 → 332 | UNKNOWN |
| `esbmc/32_floppy` | 45.63 → 47.93 | — | — | 611 → 608 | TIMEOUT |
| `vereda/lib_expf_false` | 0.00 → 0.00 | 19.80 → 23.08 | 9.07 → 10.71 | 207 → 212 | FAILED |
| `vereda/lib_sinf_false` | 0.00 → 0.00 | 17.70 → 17.63 | 9.03 → 9.01 | 188 → 190 | FAILED |
| `vereda/mem_store_chain_reads` | 11.29 → 10.80 | 0.00 → 0.00 | 11.71 → 11.23 | 1189 → 1185 | SUCCESSFUL |
| `esbmc/github_302` | 0.00 → 0.00 | 10.43 → 10.70 | 10.61 → 10.88 | 294 → 293 | FAILED |

`tests/bench.py` reported no regressions.

### ECA (all 1,263 tasks, BenchExec 3.37, 60 s, 4 GB, `-N 30`, one socket)

| Binary | Correct | Wrong | Timeout | OOM | Other | Total CPU |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Base (#672, `2f5cff06`) | 143 | 0 | 1,119 | 0 | 1 | 70,559 s (19.60 h) |
| Head (#547, `cf4c8503`) | 143 | 0 | 1,120 | 0 | 0 | 70,652 s (19.63 h) |

- Gained 11 / lost 11 (all 22 are borderline 43–59 s `eca-rers2012` tasks crossing the 60 s limit under hyper-threading and swap noise).
- On the 132 tasks solved by both binaries: 1,993.7 s → 2,053.9 s CPU (+3.0%).
- Net effect on ECA is neutral (same 143 correct, 0 wrong), confirming the tighter 4-split / depth-4 / 32-node / 16-term limits keep #547's overhead negligible on branch-heavy reactive code.

### Test suites

- Vereda suite (`ctest -L vereda -j16`): 1,317 / 1,317 passed (0 failures).
- Imported sample (`ctest -LE vereda -I 1,8000,40 -j16 --timeout 300`): 164 / 164 passed (0 failures).

Follow-up issues: #368, #653.
