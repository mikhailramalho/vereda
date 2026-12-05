# Where the walk time went in BenchExec run 47245510813

Run 47245510813 (main at ebbd4b6d). Using stats.py, I looked at the sets where the walk takes a large share of the CPU time, then reproduced and profiled one task from each group on current main.

## uthash: merging allocation failures that only spin

`uthash_FNV_test9-1-memcleanup` timed out near bound 260. A step's walk time grew with the bound: 1.1 s at k = 221, with 220 symbols. A DWARF profile (perf, 30 s) put 83% of the time in `Memory::ite`, called from `Walk::merged` in `block()`.

The test follows each malloc with `if (!p) while (1) {}`. The endless loop sits outside the loop around the malloc, so every iteration's failure edge leaves that loop and arrives at the `if.then` block. At bound k, that block merged k memory states that differ in about k cells each. The walker then dropped the merged state at the loop header, since an endless loop ends its paths (ESBMC's `assume(0)`).

The fix treats a block that only branches into an endless loop the way `abort` is treated: as an exit that needs no memory, except under termination. Its arrivals are not merged, and an allocation whose failure goes there is taken to succeed.

I re-ran the 128 uthash memory-safety runs that timed out. Each had a 60 s cap, with 10 runs at a time on the loaded main machine, so the times are not comparable with BenchExec's:

| Property | Before | After |
|---|---|---|
| valid-memcleanup | 56 timeouts | 22 correct TRUE, 11 correct FALSE (about 50 s each), 23 timeouts |
| valid-memsafety | 72 timeouts | 72 timeouts |

The valid-memsafety variants call `exit(-1)` on failure instead of spinning. valid-memtrack inspects memory at exit, so their per-iteration states are still merged (#880).

## NoOverflows-Juliet: `recv` and `atoi` (fixed by #845)

All 684 NoOverflows-Juliet timeouts are `_good` tasks that read their input with `recv` and `atoi` (connect_socket and listen_socket). ebbd4b6d had no model for `recv`, so `atoi`'s loop did not end. On `CWE190_Integer_Overflow__int_connect_socket_add_04_good`:
- ebbd4b6d was still unrolling at bound 53 after 30 s;
- current main, with #845, answers TRUE at bound 15 in under 2 s.

## NoOverflows with no check left (#870, #877)

I prepared every NoOverflows task with current main and capped each run at 5 s. 597 tasks have no overflow check left after IR preparation, all labelled `true`. #877 answers them without a walk.

## ReachSafety-ProductLines: steps, not walks (#878)

234 timeouts, all labelled `true`. main's loop never ends, and the only check at each bound is its unwinding assertion. The bound grows by 2 per step, and each walk and solve takes a few milliseconds, so the cost is the number of steps.

Follow-up issues: #878, #880
