# When inner refinement repeats on apache-get-tag

At abb0c9552 the sequential run spends its entire 90-second budget
at step depth one. Carrying inner refinement across depths cannot
shorten that prefix. The timings in #2046 came from the one-step base
advances in #2050. Main still doubles the base between retries.

I ran the four configurations concurrently on
`apache-get-tag.i.p+sep-reducer` from loop-invgen, using `-m32`,
`--incremental-bmc` and the unreach-call property. The YAML expects
TRUE. Each wall time includes compilation and comes from one run.

| Mode | Maximum k | Wall seconds | Outcome |
| --- | --- | ---: | --- |
| `--k-induction` | default | 90.18 | limit reached at base 15 |
| `--k-induction-parallel` | default | 56.85 | TRUE at step depth 3 |
| `--k-induction` | 3 | 38.04 | TRUE at step depth 2 |
| `--k-induction` | 7 | 84.68 | TRUE at step depth 2 |

The first sequential step encounters an inner cut at `main:label_2454`.
It asks for the transition, then header candidates, then comparison
candidates. Before those retries the base advances to 3, 7 and 15.
Solving the first two takes 0.972 and 33.620 seconds. The last solve
is still running at the limit.

The two `--max-k-step` controls let the step finish once the base
reaches the cap. At depth two with the cap of three, the three queries
that rediscover the refinement take 7.153 seconds in total. The parallel
step repeats them at depth three in 10.021 seconds. These sums include
each walk and solve up to the decision to try comparison candidates.
They exclude checking those candidates. The parallel base runs
concurrently, so these costs do not directly predict wall time savings.

The repeated queries are measurable once a second depth runs. Leave
the driver unchanged for this timeout. Any reuse experiment should
still check candidate entry and preservation at the new depth and
account for cases where deeper unrolling discharges the cut.

Follow-up issues: #2046.
