# Pointer phis that advance and reset from memory (#376)

The original refusal in #341 is already gone for ordinary pointer increments.
Changes #1043 and #1060 collect fixed object terms, then choose an object and
an unrestricted offset of the target pointer width. The separate link
analysis follows complete pointers when the next load address depends on
the current pointer.

The distinction matters for a cursor that increments until it reaches an
endpoint and then starts over at a pointer read from memory. In the new
tests, a helper stores either array base in a global slot before the loop.
The prepared IR retains a load of that slot on the reset arm and a GEP on
the other arm. Main sends the load through link analysis, which rejects
the shifted incoming value. Simply removing that refusal would miss the
incremented pointers when computing the closure.

## Coverage argument

A simple in-loop load from an address fixed at the header can supply another
root. Require a concrete nonzero slot object, a constant offset and enough
space for the complete pointer. Test the size before subtracting the width
so the bounds check cannot wrap. The first byte's stored provenance supplies
the object in the memory model. Reject possible integer and garbage provenance.
Even unchanged integer bytes could decode to a different object after a new
allocation.

Read the slot on a copy. Include its underlying objects in the lifetime
audit using LLVM's `getUnderlyingObjects` and treat its target as symbolic.
Reject planned writes to the slot object. After all memory effects, including
calls and field storage, check equality of both the loaded pointer and the
stored object term under the entry guard. This also rejects conversion to
integer provenance that happens to give the same pointer on the first read.
The real iteration still executes its load and checks.

At entry the seed is included. Each reset supplies the same object term,
GEPs and bitcasts preserve the object, and both arms of joins are included.
Induction therefore covers every reachable header object. A fresh offset
per phi includes one-past and invalid offsets even when no access occurs.
No link closure is used for these offsets. Mixed fixed and phi-relative
loads, volatile or atomic loads, and uninitialised-byte tracking on these
resets remain unsupported.

## Verification

The transition test asks the solver to exclude all objects except the two
array bases and to admit offsets 0, 16, 4096 and the maximum 64-bit value
for each. It also rejects a write to the slot and checks the initialization
fallback. On both 32- and 64-bit targets the safe case goes from UNKNOWN
at bound 4 to a proof by induction at bound 1. The twin omits the second
element of the reset array from the allowed set. Choosing that array
reaches the omitted element on visit four and both binaries report FAILED.

Across 60 configurations from 53 files, the only verdict changes were the
two proofs above. The sample used the tests' own flags and final property
verdicts. Native Clang 21 ASan and UBSan checks at 64 bits agreed with the
twins. The sandbox rejected native 32-bit launches with SIGSYS, so the
same instrumented 32-bit binaries ran under qemu-i386 with matching
outcomes. Neither width reported a sanitizer violation.

Follow-up issues: prove reset coverage for symbolic slot addresses and recurrences mixing resets with cursor-relative link loads.
