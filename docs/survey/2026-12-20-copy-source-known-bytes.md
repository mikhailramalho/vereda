# Copy sources and current known bytes

Large copies retain provenance arrays from the time of the copy. Filtering those
arrays with current known bytes loses pointers when the source is subsequently
cleared. The walk now carries a historical-source bit in its memoization key,
preserves it across stores and choices, and sets it on copy-source edges. Current
known-byte filtering and shared-root reuse apply only to current roots. The bit
also distinguishes overlapping self-copies from the current destination.

A partial copy retains the old destination array for bytes outside its range.
For constant root keys without a known-byte override, the walk resolves provenance
in current memory before adding an edge. This excludes old pointers overwritten
by zero copies without excluding historical pointers in copied source snapshots.
Symbolic keys retain the existing conservative treatment.

The speculative-edge predicate is shared by graph discovery and path delivery.
The arbitrary-edges-not-roots mutation changes that predicate in both phases,
and is checked separately alongside the false-proof mutation gate.

Seven regression programs cover source clearing, unknown destinations, kept and
small copies, zero overwrites, kept allocations, and overlapping memmove. The
source-clearing test covers 1023, 1024, 1025, 1500 and 4096 bytes at both pointer
widths. Opaque calls use an unconstrained function pointer builtin; native
validation supplies a function that writes through the copied pointer.

Before the change, 1023-byte copies report FAILED, while all larger sampled
sizes incorrectly report SUCCESSFUL at both widths. After the change all report
FAILED. Zero overwrite changes SUCCESSFUL to FAILED. Both safe leak controls
change FAILED to SUCCESSFUL. Unknown destination, kept pointer and small copy
remain FAILED.

Native ASan/UBSan executions reach abort in every negative reachability control;
with LeakSanitizer, both safe leak programs exit cleanly and the overwriting
copy reports the leaked allocation, matching the expected verdicts.

The named vmwgfx main3 sample at unwind 1 and 32 bits takes 65.334 s and 4190 MB
at the walk stage before, versus 54.203 s and 4099 MB after. These local timings
show no added cost. The baseline solver subsequently exhausts the required 8 GB
address-space limit; the walk measurement is available independently.

The full vereda label covers 9084 tests: 8957 passed, 126 existing skips, and
one native concurrency scheduling failure that passed on a standalone retry.
All 16 new regression invocations pass. The imported memory suites report
zero failures across 162 tests, including existing skips. The standalone
arbitrary-edges-not-roots mutation is caught by the shared predicate change.

The full CI mutation gate catches all 20 mutations (93.295 s), with zero
unnoticed or invalid experiments.

Follow-up issues: none
