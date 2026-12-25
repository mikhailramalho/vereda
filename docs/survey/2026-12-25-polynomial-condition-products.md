# Polynomial conditions without products

After a summarised loop, each integer equality test asks
`Terms::polynomialCondition` whether its two sides are the same polynomial.
It walked both sides and built projected copies of them before it found that
neither held a product. In profiles of 526 benchmark runs of up to 30 s, three
spent 0.04 to 0.5 s here, and all of their 668,565 calls ended that way.

The product cache on each term now also records constant scales, and a pair
without any product stops before the projection. The cache walk visits every
node the projection would, so the answer cannot change.

User-space instructions, in billions, mean of three runs, k-induction with
incremental bounds, 32 bits:

| Program | Last bound | Before | After |
|---|---|---|---|
| `array-examples/standard_allDiff2_ground` | 1023 | 46.87 | 46.69 |
| `array-examples/data_structures_set_multi_proc_ground-1` | 511 | 24.62 | 24.56 |

The first gain, 0.4%, is larger than the spread between runs. The second,
0.2%, is not. `recursified_ps4-ll`, `recHanoi01` and `dijkstra-u` do not
change (one run each).

Two more changes were measured and not adopted. Remembering the result for
each pair of arms in `pointwisePolynomial` removes repeated work that doubles
with each independent choice in a sum, but no program measured reached that
case. Keeping the list of facts a guard implies for one
`polynomialEquality` query saved nothing beyond the spread between runs.

Follow-up issues: none
