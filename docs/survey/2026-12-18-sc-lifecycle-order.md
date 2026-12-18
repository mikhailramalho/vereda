# Read sources across thread creation and join

For #2079, propagate the part of each thread known to precede an event
when its guard holds. A create orders the parent through the spawn. A
successful join of a known target orders that worker through its end.
The walker already requires completion and a strictly earlier end for
that case. Keep the completion guard on the order edge even when the
call marker covers more paths. Detach and ambiguous handles contribute
no join edges.

Traverse an incoming edge only when the reached guard implies its guard.
The source guard is then known, so the traversal can cross a join and a
later create. The ledger's program order includes disabled instructions.
The traversal proves order, but a write also needs a guard proof and a
definite alias to eliminate earlier sources. If either proof fails,
retain the candidate and let the solver choose.

Compare the merged baseline f122ec577 with order pruning. A main thread
checks an atomic integer before create and after join. Its only worker
stores 1 through 8 in straight-line code. The first read excludes all eight
stores and the second needs only the last. There were 16 source bounds
before and one after. Median wall seconds across three alternating pairs
were 0.265 and 0.243. Both proved both assertions. With the same pairing
the shared heap forwarding safe case went from 1.896 to 1.733 seconds and
the failing case from 1.649 to 1.594. All verdicts matched.

For pthread-wmm use ILP32, unreach-call and unwind three. Run six pairs
concurrently, one version at a time per input, then repeat with the order
reversed. Count source-clock lower bounds in the SMT dumps. Times include
compilation. Each column of times gives the first and second runs in seconds.

| Input | Bounds before | Bounds after | Before | After |
|---|---:|---:|---:|---:|
| mix001.oepc | 781 | 750 | 41.86 / 37.94 | 42.45 / 43.05 |
| mix001.opt | 465 | 440 | 36.64 / 36.24 | 31.95 / 31.44 |
| mix002.oepc | 463 | 453 | 26.34 / 26.33 | 37.14 / 36.14 |
| mix002.opt | 464 | 439 | 32.64 / 31.94 | 33.05 / 33.54 |
| mix003.oepc | 462 | 452 | 29.24 / 29.53 | 32.84 / 32.94 |
| mix003_power.opt_pso.opt_rmo.opt_tso.opt | 463 | 438 | 27.83 / 27.64 | 34.54 / 34.04 |

All 24 runs produced FALSE_REACH. The six formulas shed 126 bounds.
Only mix001.opt ran faster in both pairs. Keep the smaller encoding
for proven lifecycle order, with no claim of a uniform solver speedup.
