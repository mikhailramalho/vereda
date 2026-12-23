# Thread publication and handle checks

Compared a Release build of 76baac707 with the indexed walker on Linux x86-64.
A worker stores the addresses of 1,500 distinct global integers into 1,500
distinct global pointer variables in straight-line code. Main joins and checks
the first pointer. With unreach-call and --dump-smt-only, the three paired
walk times in milliseconds were 1234/794, 1396/1010 and 1619/1113. The last
two pairs ran alongside regression tests. Median peak memory was 94 MB on
both builds. This is a synthetic walk measurement.

Publication uses a separate set from shared data access because the two
admission policies differ. Symbolic objects retain the full ordered test.
Code pointer equality and live stack checks remain separate. Handle audits
bucket stores by the exact object term they previously compared. The load
index retains every instance. For result definedness we skip trivial true
entries and visit the remaining entries for that load in original order
without regrouping the conjunction. Handle claims retain the complete list.

The emitted SMT matched on both the 500 and 1,500 store cases, and on
sc_lifecycle_choice_handle_safe, sc_shared_heap_handle_safe,
sc_lifecycle_partial_handle_unknown,
sc_lifecycle_uninitialized_shared_handle_unknown and
thread_handle_guarded_array with --property unreach-call. Both malformed
handle controls kept their diagnostics. The handle and result indexes
were not timed separately.

Follow-up issues: none.
