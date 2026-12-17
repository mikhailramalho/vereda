# Callback arguments loaded through foreign slots (#1898)

The [callback frame](2026-12-17-induction-callback-frame.md) bounds the
writes of a lowered unknown call by the transitive closure of all its
arguments and external storage. A helper can load the argument from a
field reached through another pointer. Its load has no binding in the
loop owner's frame. Reading the field only once would miss later stores
that redirect the call.

## Source slots and destinations

Trace the argument backwards through caller actuals, selects and phis.
Record each constant displacement at which a pointer must be loaded.
Stop at a value already available in the header frame. In particular,
a saved load keeps its original binding even if its source has since
changed. If a shared operand needs incompatible chains, keep full havoc.

Before mutating the header, check each source address and the provenance
of every pointer byte. At each hop take the union of the entry value
and every overlapping whole-slot assignment certified by the existing
[assignment analysis](2026-12-17-foreign-pointer-assignments.md).
Only the last pointers enter the callback closure. Intermediate pointers
can lead to further loads without their objects being written.

The memory check rejects a source that any other writer could change,
including a callback in the same loop. It also rejects partial writes.
If that check fails, retain full havoc for both data and pointer tags.
These cases do not justify treating a retained address of a returned
callee's local as live. The lifetime and allocation history checks
remain in force.

## Comparison with 891a4e390

All three positive tests below returned UNKNOWN through bound three
before the change and proved by induction at bound one afterwards on
both ILP32 and LP64. Each has a negative control that delays observing
a callback write until iteration three, counting from zero. Both builds
reported FAILED on all six negative runs with a limit of six.

| Case | What the test distinguishes |
| --- | --- |
| callback_chain | Two calls to one helper with different two-hop paths |
| callback_assignment | A whole-slot store changes the next iteration's intermediate object |
| callback_saved | A pointer saved before its source is overwritten |

Repeated the ten LDV inputs from the callback frame survey using
SV-Benchmarks eb5dbd4c217, the same LP64 unreach-call settings,
incremental BMC with k-induction up to three, entry ldv_main0 and
a 12 second deadline including compilation. Both builds proved all
ten. The new proofs in this comparison are confined to the tests.

Follow-up issues: #1898
