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

## Every way a failure exits

A failure often does more than call `exit`. With `fprintf(stderr, ...); exit(-1);` the block holds two calls, and with `exit(i)` it takes `i` through an LCSSA phi, since it lies outside the loop. Neither block had the one-call shape, so both still queued an arrival per iteration, and both kept the stale roots: `tests/vereda/memtrack_exit_print_loop_failure.c` and `memtrack_exit_code_loop_failure.c` expect TRUE, where main and the first version of this change gave FALSE_MEMTRACK.

Now `arrive` walks a block at once when every path from it ends at `unreachable` (after `exit`, `abort` or another call that does not return), under valid-memsafety and valid-memcleanup. The blocks on those paths must lie outside any loop and call only functions without a body, and the instructions on all the paths, counted once per path, must add up to at most 64. The block's phis take the arriving edge's values, and the blocks after it are reached the same way, each arrival walking its own copy. This is what `block()` does to the merged arrivals, one arrival at a time: each copy has its own guard, state, facts and phi values, and nothing after the region reads what it writes. `memtrack_exit_phi_root.ll` and its twin check the phi: without debug records, the phi that the exit block stores in a global is the only root, and it takes the list or the new node depending on which failure arrives.

The limit bounds what each arrival adds. The region is walked once per arrival, every path of it in full, so a branch in the region doubles the cost of what follows it. The failures in the variants and tests here take 2 to 9 instructions; 64 still lets a failure print, branch on a flag and print again, and keeps a long error path that frees and logs many objects merged as before. Above the limit, and for a block that `exitsWithoutMemory` already merges without memory, nothing changes.

Three ends stay with the merge:

- A call to a function with a body. The walk of such a call is suspended (`pendingCall`), and the driver resumes it at that block's place in the function's order (`finishBlock`), which would skip the blocks between the arriving edge and the region. A wrapper like `fail() { exit(-1); }` needs none of this: it returns on no path, so the edge after the call is never taken, and each call is already walked in its own frame with that iteration's values (`memtrack_exit_helper_loop_failure.c`). A program that calls `atexit` has `__vereda_atexit_run` (a model with a body) called before each exit, so its failures keep the merge; they are as correct as before, not faster.
- The entry function's return. Each arrival's leak check there reads every pointer in its state again (`Memory::pointers`), while the merged state is read once. With `return -1;` inside the loop, clang joins the failing and the normal path in a cleanup block inside the loop, so each iteration's state already holds that join's `ite`s, and the walk went from 4.0 s to 76 s at 150 iterations.
- Any other property (below).

### Measurements

Walk time in seconds, median of 3, valid-memsafety, `--unwind` one past the loop's count, on cores 70-79 of the main machine with 5 runs at a time. main is 877d56ec, PR the first version of this change (0ef11670), "with return" this rule with the entry function's return counted as an end, and final this rule.

| variant | iterations | main | PR | with return | final |
|---|---|---|---|---|---|
| `exit(-1)` | 150 | 0.76 | 0.28 | 0.27 | 0.28 |
| | 300 | 3.32 | 1.16 | 1.15 | 1.12 |
| `fprintf; exit(-1)` | 150 | 0.78 | 0.64 | 0.30 | 0.30 |
| | 300 | 3.26 | 3.09 | 1.23 | 1.22 |
| `exit(i)` | 150 | 0.71 | 0.68 | 0.27 | 0.27 |
| | 300 | 3.20 | 3.02 | 1.14 | 1.14 |
| `return -1` | 150 | 3.99 | 3.99 | 76.3 | 3.98 |
| | 300 | 31.5 | 30.9 | > 300 | 31.1 |
| `fail()` | 150 | 0.28 | 0.28 | 0.27 | 0.26 |
| | 300 | 1.19 | 1.16 | 1.13 | 1.17 |

The `return -1` variant keeps main's cost, which comes from the merge at the cleanup block inside the loop, not from the end.

I ran the 192 uthash valid-memsafety tasks again with main (877d56ec, which has #879) and final, 60 s each, 4 runs per binary at a time on cores 70-79. No verdict changed: 54 correct TRUE, 62 correct FALSE and 76 timeouts for both. On the 42 timeouts that got past bound 20, summed over the bounds both finished, the walk fell from 761 s to 21 s and solving rose from 1454 s to 2144 s. The final bound went up in 21 of them and down in 11; the median stayed at 93. uthash's failures only call `exit(-1)`, so this matches the first version.

### Other properties

Merging arrivals costs under any property, so I built the rule for every property but termination and compared it with final. Under unreach-call, where the one-call exit block already merges no memory, the walk of the other variants fell: `fprintf; exit(-1)` from 2.76 s to 0.16 s and `exit(i)` from 2.68 s to 0.06 s at 300 iterations, with the same TRUE. But `ctest -L vereda` with that binary failed one test, `check_flags`: for `return 1 << n;` under `--ub-shift-check`, the answer named "arithmetic overflow on shl" instead of "undefined behavior on shift operation shl". The sanitizer's handler block is such a region, and walked on arrival it made its check before the other one, which then came first. The answer changed, so the rule stays with the two properties that inspect memory at the end. (Under no-overflow these programs have no check left and are answered without a walk.)
