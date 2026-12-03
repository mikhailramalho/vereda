# Remembering the conditions `given` finds no bounds in

`Terms::ite` asks `given` to simplify each data arm under its condition, and
`given` asks `narrow` which bounds the condition puts on its terms. On
uthash_SFH_test9-2 at `--unwind 200`, a perf profile of the walk put about
45% in `narrow`, its `literals` callback and the fact-trie writes it feeds.
Counting `given`'s calls showed 3.76 million of them, over only 1,206
distinct conditions and polarities, and `narrow` found no bounds in any; not
one call changed its term. The conditions are the guards of allocations that
may fail, which every ite over memory built under them carries.

`narrow` asked with no known bounds depends on the condition alone, so
`Terms` now keeps the set of conditions (with polarity) it found nothing in,
and `given` returns its term unchanged for those without asking again. The
set goes with the other walk tables once the walk ends.

The formula is byte for byte the same as main's (`--dump-smt-only`, bounds
200 and 400). Walk time, local machine, two runs each on one core:

| bound | main | cache |
|---|---|---|
| 200 | 6.02 s, 6.00 s | 3.86 s, 3.92 s |
| 400 | 39.4 s, 38.9 s | 19.1 s, 19.4 s |

Peak memory is unchanged (568 MB and 2.09 GB). With
`--force-malloc-success` the walk at bound 200 takes 0.07 s, so allocations
that may fail still cost most of the walk.

## After #798

#798 keeps one arrival's memory at a block that only calls exit, _Exit or
abort, which removes the merges whose ites made most of these requests: with
it, the walk at bound 400 takes 0.67 to 0.69 s without the cache and 0.70 to
0.71 s with it. Under `--property=valid-memsafety` the merges stay, and so
does the gain (total time to the SMT dump, identical with and without the
cache, two runs each):

| bound | main (with #798) | cache |
|---|---|---|
| 100 | 1.47 s, 1.45 s | 1.01 s, 1.00 s |
| 200 | 6.34 s, 6.21 s | 4.12 s, 4.17 s |

`Terms::bound` gives a summarised loop's index a bound after the index is
built, which can give bounds where `narrow` found none before; a new bound
now empties the set.
