# Checking buffered formats from table rows

The error-call proof in #2071 needs a complete set of simple formats before
it can skip a closed formatter. A table initializer alone cannot supply that
set. A row may change, another pointer may replace the table, and a sentinel
may have no format.

For a constant-stride pointer loop, enumerate rows from the initial pointer.
Check uses of the table and its optional containing pointer slot across the
module. A store to a separate descriptor field is harmless. An overlapping
store, an escape or an unknown writer sends the call through ordinary
verification. Read only exact initializer fields. For each row, a comparison
on that row can exclude a call or a backedge when the impossible edge
dominates it. Require a proven stop within the initializer and check every
remaining literal against the promoted arguments.

The guarded test skips an unsupported conversion and stops at a null
sentinel. Other tests retain UNKNOWN for a reachable unsupported conversion,
a reachable null, a replacement format or a redirected table. An error
after the second formatted write still fails verification.

## Measurements

Both staging speakup_soft tasks in SV-Benchmarks eb5dbd4c,
ldv-linux-3.4-simple, previously reached the unsupported conversion at
bound 3 (#2070). With the unreach-call property, --incremental-bmc and
--k-induction, a 60 second wall limit and 4,000 MiB address space, both
now return TRUE in about 0.4 seconds each including compilation. The
32_1 task uses invariant global loads. The 43_1a task has no reachable
error calls even without pruning those branches.

Follow-up issues: none
