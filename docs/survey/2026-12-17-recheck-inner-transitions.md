# Recheck inner transitions at deeper induction bounds

On apache-get-tag.i.p+sep-reducer, two steps reach the same inner loop
at the second depth. Remembering the choice per step saved only two
queries. The step that blocked the first round had yet to discover the
transition and both candidate families, so it still spent three queries
finding them.

Record the header and the candidate families that a successful step
used. Any fresh step at a greater depth can try those choices. It
generates candidates locally, respects previous rejections and checks
entry and preservation again. Local hypotheses apply only within the
inner transition, even if the same function also runs sequentially.
Resumable walks keep their own solver. If rechecking fails, restore the
candidate list and rejection history and retry ordinary unrolling, which
may now close the cut. No base advance occurs for that speculative try.

I compared 891a4e390 and the change on the loop-invgen task with
`-m32 --incremental-bmc` and the unreach-call property. Each mode ran
once per version, concurrently with the other runs. Wall seconds include
compilation and vary with contention. Retry seconds sum the baseline
walk and solve times for the five rediscovery queries at the deeper
depth. Both versions rejected the same two comparison candidates there.

| Mode | Maximum k | Baseline wall | Changed wall | Retry seconds | Both results |
| --- | --- | ---: | ---: | ---: | --- |
| Sequential | default | 90.10 | 90.09 | none | limit at base 15 |
| Sequential | 3 | 41.75 | 37.22 | 10.824 | TRUE at depth 2 |
| Sequential | 7 | 80.38 | 75.08 | 6.503 | TRUE at depth 2 |
| Parallel | default | 57.56 | 48.22 | 14.265 | TRUE at depth 3 |

The three completed controls went from nine step queries to four at
the deeper depth. The default sequential run remained at depth one
throughout the time limit, before reuse could apply. The base schedule
is unchanged.

Follow-up issues: none
