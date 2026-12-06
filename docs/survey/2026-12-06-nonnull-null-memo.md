# Invocation-local null memo in nonNull (#998)

Measured on the main machine at main `2cb2818a`, with single-bound SMT-only runs.

`nonNull` already memoized its own traversal, but each choice's `isNull` queries started independent null memos. Instrumentation counted uncached first node visits inside these inner traversals (excluding ready frames and memo hits).

| Task | Property / width | Bounds | Base inner visits | Shared-memo inner visits |
|---|---|---|---|---|
| array-realloc-2 | no-overflow / ILP32 | 15,31,63 | 0,0,0 | 0,0,0 |
| simple_built_from_end | unreach-call / ILP32 | 7,15 | 303,3167 | 80,408 |
| dll-middle-data | valid-memsafety / LP64 | 5,11 | 0,0 | 0,0 |
| array-realloc-3 | no-overflow / ILP32 | 15,31,63 | 0,0,0 | 0,0,0 |
| alternating_list-1 | valid-memsafety / ILP32 | 3,7,15 | 90,1134,10710 | 42,270,1302 |

The extra tasks were selected by reading sources after consulting nightly growth data. `array-realloc-3` has a recorded whole-walk exponent of 3.417 and carries safe-realloc results through a loop; `alternating_list-1` has exponent 3.347 for memsafety and carries nullable allocation results through list construction and traversal. The former did not exercise this particular inner traversal. The latter and simple_built_from_end show superlinear inner visits.

The change adds a memo-taking private isNull overload and passes one map throughout each nonNull invocation. Map membership distinguishes no special identity (`Term()`) from a Boolean false identity; all fallback equalities and ITEs retain their previous construction behavior. The map dies at invocation return, so later nullEq insertions cannot make a subsequent access stale. No new heuristics, limits, budgets, or check suppression were added.

The regression test covers nested nullable choices at D=16,32,64 in both widths, reuse of D+2 memo entries across longest-first suffix queries, cached empty results, false identities, null pruning, and fresh identities on the next invocation.

All 78 SMT dumps across the 13 measured bounds are byte-identical within each bound, comparing instrumented base/candidate and two uninstrumented base/candidate pairs. Back-to-back timing does not demonstrate a meaningful whole-walk speedup: simple at k=15 takes 0.038/0.037 seconds on base and 0.037/0.037 on candidate; alternating at k=15 takes 3.632/3.771 on base and 3.525/3.841 on candidate. Walk peak memory is essentially unchanged (simple 41 MB; alternating 48 MB on base and 48/47 MB on candidate). The exact redundant traversal is removed, but it is not a dominant measured cost here. Whole-walk totals still include multiple accesses to growing chains.

The own suite passes with the new unit test.
