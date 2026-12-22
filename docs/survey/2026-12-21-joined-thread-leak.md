# Joined thread leak checking

The flag combination `--memory-leak-check --no-reachable-memory-leak`
selected reachability checking, but only `valid-memsafety` selected the completed
thread event ledger. The ordinary exit check instead inspected private memory
states: main never inherited a worker allocation, and a worker return could not
construct the process-wide reachability graph. This produced a wrong successful
verdict for a joined worker losing its allocation. Threaded free was also rejected
for the flag combination.

Use `tracksLeaks()` consistently to select the ledger, exit roots, and suspended
frame roots. Reachability flag checks now use the same allocation/free guards,
final shared bytes, heap edges, and global roots as the property-file check.
Cleanup checking retains its existing separate behavior.

Join constrains the selected worker to finish before the join completes and
connects its returned pointer to the result slot. It does not copy the worker heap
into main's private memory state. A returned pointer must remain reachable or be
freed; joining does not itself make an allocation a permanent root.

Completion, rather than join status, remains the rule. All completed workers
permit the final leak graph, even without joins. At process exit with unfinished
workers, unresolved lost allocations cause the existing suspended-roots unwinding
obligation instead of a definitive leak report. Proven roots can still establish
safety. No new scheduler or reachability heuristic is introduced.

Regression cases cover loss, retention through a join result, globals, reachable
heap storage, and free, with both pointer widths and induction for loss.

Each new test, built natively with clang's AddressSanitizer, UndefinedBehaviorSanitizer
and LeakSanitizer, agrees with its expected verdict: LeakSanitizer reports a leak only
for the lost case, and the four others exit cleanly.

The timing sample consists of the 45 existing C tests matching
`thread_memtrack_*`, `thread_*heap*`, or `thread_*free*`, using each first RUN
configuration. Three runs of each binary produced identical verdicts throughout.
The sum of per-test medians was 27.161 seconds on main and 25.702 seconds with the
fix (ratio 0.946); the median individual ratio was 0.982. No test exceeded both a
1.5 ratio and 0.5 seconds of added time. These shared-machine measurements include
concurrent validation load and do not establish a speedup.

All 11 new regression configurations pass. The full vereda CTest inventory was
run in shards: 9,224 passed and 127 intentionally skipped, with no unresolved failures
among 9,351 configurations. Guard mutation caught all 22
pinned mutations, with zero unnoticed or invalid experiments. The original reproducer now reports FAILED.

Follow-up issues: none
