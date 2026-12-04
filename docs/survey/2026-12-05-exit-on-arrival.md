# Walking a block that ends the program when it is reached (#880)

Under valid-memsafety, a block that only calls `exit` or `_Exit` checks valid-memtrack there. In uthash's valid-memsafety variants, every iteration's allocation failure reaches one such block outside the loop (`if (!user) exit(-1);`). The walker queued each failure as an arrival and merged their memory states when it reached the block, after the loop. At bound k that meant merging k states that differ in about k cells each.

The merge had a second problem. By the time the block came up, the frame's values were bound to the last iteration's, and `untracked` takes the named values as roots. So a failure in an earlier iteration was checked with roots from the last one. In `tests/vereda/memtrack_exit_loop_failure.c`, the node that the failing iteration allocated is held only by its local `n`. main gave a spurious `FALSE_MEMTRACK` there, though `n` is still in scope at the exit.

## Change

`arrive` walks such a block (valid-memsafety at exit and _Exit, valid-memcleanup at those and abort) right away, with the arriving path's guard, state, facts and values, and queues nothing. The block holds only the call, so nothing else depends on the order. Inside a loop transition or a summarised iteration, the old merge stays.

## Measurements

I ran all 192 uthash-2.0.2 valid-memsafety tasks (sv-benchmarks 55691fce, ILP32) with main (51ac7722) and with the change. Each run had a 60 s cap, with 5 runs per binary at a time on cores 40-49 of the main machine.

| | main | change |
|---|---|---|
| correct TRUE | 54 | 54 |
| correct FALSE | 62 | 62 |
| timeouts | 76 | 76 |

No verdict changed. On the 50 timeouts that got past bound 20, summed over the bounds that both binaries finished:

| | main | change |
|---|---|---|
| walk | 760 s | 22 s |
| solve | 1475 s | 1948 s |

Near bound 80 a step's walk fell from about 1.2 s to 0.03 s, and stayed flat as the bound grew. Solving went up by a third. Each arrival now has its own `untracked` query, with its own reach and rank symbols over the heap graph, where the merged state had one. Over all steps, the time fell by 12%. The final bound went up in 24 of the timeouts and down in 11; the median rose from 78 to 80.

The tasks still time out. Their loops run 1000 times, and solving, not the walk, now takes most of each step. The `nondet` variants that time out stop at bound 3 or 5. Neither has anything to do with the merge.

## Not adopted

Walking each arrival separately in `block()` (the issue's first suggestion) cut the walk too, but kept the stale roots. On `uthash_FNV_test10-2` it also made each step's solve about 2.5 times slower (2.2 s to 5.2 s at bound 61), so in 60 s the run reached a lower bound than main.
