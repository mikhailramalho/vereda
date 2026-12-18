# Equal stores in the SC read encoding

For #2079, a cell with at least two writes of the same term and no other
writes needs no source clock. The latest preceding write, if one exists,
must have that value. Test existence with the same guard, alias and order
conditions as the source bounds. A read without such a write must match
initialization. An RMW cannot supply its own input.

Compare a release build of 39e921743 with this change. Two workers each
execute 32 straight-line assignments to a zero-initialized global
`_Atomic int`. After creating the workers, main loads the flag twice and
asserts that the first observation is no greater than the second.
Use unwind two and alternate the order of the two verifiers for five pairs.
Both versions proved the assertion throughout. Times are median solve
seconds. Each control dropped from two source declarations to zero.

| Stored value | Main | Equal stores |
| --- | ---: | ---: |
| 1 | 0.283 | 0.173 |
| 0 | 0.096 | 0.012 |

An earlier version compared values per read after alias and local-order
filtering. It also folded single writes. Across the six pthread-wmm mix001
through mix003 variants at unwind three, ILP32, unreach-call, that removed
397 of 1,143 source clocks. Five of six paired runs took longer. The largest
increase was mix002.oepc from 25.83 to 36.45 seconds. A cell-wide check
that still folded single writes removed 196 clocks and also had mixed
timings. Each pair ran serially in alternating version order, with six
pairs in parallel. All verdicts were the expected FALSE_REACH.

Keep single stores on the ordinary path. The final rule produces identical
SMT commands on all six inputs, so it targets repeated publication without
changing those solver queries. Join-based pruning remains separate under
#2079.
