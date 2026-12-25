# Defer heap separation until an address is observed

## Separating the two changes in #2713

The pointer-byte analysis can enable reuse even for uthash count loads.
Turning off that analysis in a diagnostic build brought FNV test10-1
(cleanup) and FNV nondet test2-2 (overflow) down to 0.7 and 6.5 CPU
seconds. Leaving the analysis in place but forcing fresh allocation took
0.7 and 5.2 seconds. Neither is sound for #1677.

The allocation path was publishing the layout even when no query used a
base. Deferring publication alone brought cleanup down to 4.6 seconds,
but it still took 644 MiB and overflow still exceeded a 14 CPU second
diagnostic run. Constructing all those guarded pairs up front was costly
even when none reached the solver.

## Keeping the same choices

For bounded allocations that can all fit fresh, an address-independent
model always extends to a legal placement. Keep the existing capacity and
alignment checks. Store each range once and save the immutable lifetime
array from each allocation, so later frees cannot change which objects
were live at that point. At the first base-dependent query, emit the
same guarded separations, including pairs with earlier fresh objects.
An exact dump emits the constraints in its own scope without consuming
them. Scheduled reuse and stack pair handling retain their existing rules.

This makes the pending history linear in placements. Observing addresses
can still require a quadratic number of pairs. A 32/64-bit solver test
checks that a live block cannot overlap, while a new block can start
inside a released one, both in a parsed dump and after an earlier
identity-only query.

## Measurements

Release build, ILP32, incremental BMC and k-induction, on a shared host.
The 90 rows are the correct uthash results under 40 CPU seconds in
51662789714 that were lost in 51737267461. Local measurement limits
were 60 CPU seconds per verifier and 6 GB of address space.

| Task | Main with diagnostic switches off | Deferred placement pairs |
| --- | --- | --- |
| uthash_FNV_test10-1-memcleanup | CPU limit | FALSE_MEMCLEANUP, 0.63 s, 71 MiB |
| uthash_FNV_nondet_test2-2 | Out of memory | TRUE, 5.46 s, 466 MiB |
| divbin | FALSE_REACH, 17.20 s | FALSE_REACH, 14.54 s |

The integer-only divbin control never takes the reuse path. Reintroducing
just the two unused solver arrays removed in #2713 in a diagnostic build
brought it to 5.74 CPU seconds. That sensitivity to term construction
order remains. The fix deliberately leaves unused arrays out.

All 90 uthash rows recovered their prior verdicts. The 42 memory safety
rows included 24 FALSE_MEMTRACK and 18 TRUE verdicts. All 12 cleanup
rows gave FALSE_MEMCLEANUP and all 36 overflow rows gave TRUE.
The slowest completed in 29.86 CPU seconds. Of 1,057 targeted memory,
heap, reuse, allocation, layout and address tests, 1,051 passed and six
were skipped. The seven address unit tests passed again after extending
the late-free check.

Follow-up issues: #2647
