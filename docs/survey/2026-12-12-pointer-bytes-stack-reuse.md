# Pointer representations and returned stack slots (#1677)

Recorded 2026-12-12, based on the unmerged #1681 branch.

This is a blocked draft, not a passing implementation of #1677. It fixes the
new concrete regressions but loses four answers relative to #1681.

## Pointer bytes

The observation analysis previously began only at `ptrtoint`. A union's
integer member and `memcmp`/`bcmp` can read a pointer representation without
that instruction. `keepAddressCompares` now also enables address reuse for
integer loads and byte comparisons whose ranges may contain pointer bytes.
Sources are pointer stores, including aggregate and atomic stores, and
pointer fields in global initializers. Memory transfers and `realloc`
propagate byte ranges. Analysis runs before preservation wrappers obscure
roots and before allocation attributes are removed. Known disjoint objects and known disjoint fields do not count;
unknown aliases conservatively may contain a pointer representation. Null
initializers alone do not expose an allocation's address.

The integer-field regression copies a whole structure containing a pointer,
then compares only its integer field. Reuse stays off at both widths. This
also checks that copying pointer-containing storage does not automatically
make every field an address observation.

## Stack slots

A local's address, converted to an integer before its invocation ends, may
match that local's address in a later call. With the existing observation
flag enabled, allocations now also offer returned stack slots to the same
alloca at the same function call chain, with equal size and compatible
alignment. Different recursion depths have different slot keys. Return
availability is path state, separate from lifetime-end markers: ending a
local's lifetime while its invocation remains active does not offer its
frame to another invocation.

Every offered slot must have no existing live occupant. Inductively, a new
object either lies beyond the layout's high-water mark or occupies exactly
an earlier equal-sized slot. Thus it cannot partially overlap an earlier
slot, and the live-occupant exclusion prevents coincident live objects.
This establishes live-object exclusion, not a complete native frame-layout
model: dynamic caller frames and varying stack-argument layouts have not
been validated. Stack offers never enter the heap capacity summary. Returned objects lose
the address-decoding shortcut that would otherwise hide a newer occupant.
The extra state, slot matching and layout constraints are enabled only by
`vereda.address-compares`.

## Regression and native checks

The union, `memcmp`, `bcmp`, copied-byte, reallocated-byte and repeated-call
stack regressions
have FAILED expectations and live-object SUCCESSFUL twins at `-m32` and
`-m64`. Another SUCCESSFUL test separates expired slots at different recursion
depths. The byte-reading tests contain no source pointer-to-integer cast.
The stack test makes three calls, exercising a slot's second reuse.

The 84-run matrix (14 tests, two widths, three binaries) gives the expected
answer for every new test with the change. Each of the six positive tests
changes from SUCCESSFUL on both main and #1681 to FAILED at both widths.
Every safe twin and the depth-separation case stays SUCCESSFUL; the
integer-only helper comparison keeps the flag off. The original review
probes p1_union, p2_memcmp and p19_stack also give FAILED at both widths.

All 14 C files compile natively at both widths, plain and with
`-fsanitize=address,undefined`. With glibc at `-O1`, all six positive tests
exit 42 at 64 bits and every safe case exits zero. Default 64-bit sanitizer runs exit zero without diagnostics:
quarantine and fake-stack allocation avoid reuse. With
`ASAN_OPTIONS=detect_leaks=0:quarantine_size_mb=0:thread_local_quarantine_size_kb=0:detect_stack_use_after_return=0`,
all six positive sanitizer cases exit 42 and every safe case exits zero,
without diagnostics, agreeing with glibc and the verification expectations.
LeakSanitizer required `ASAN_OPTIONS=detect_leaks=0` because of the
execution environment's ptrace restriction. Every 32-bit executable,
including sanitizer executables, is killed by SIGSYS, so native 32-bit
agreement could not be established.

## The blocker

At both widths, `kinduction_heap_field_safe.c` and
`kinduction_heap_push_safe.c` are UNKNOWN on main, SUCCESSFUL on #1681, and
UNKNOWN with this change at their prescribed bound of eight. This is four
lost answers. The false twins stay FAILED; traversal stays UNKNOWN.

The integer load through `state.buf` or a list link has an unresolved pointer
root. It therefore may alias storage containing a pointer, although these
programs only read integer payloads. Reuse turns on and the existing
historical-heap induction model refuses that mode. Ignoring unknown roots
would hide real pointer-byte observations and risk wrong SUCCESSFUL answers.
Allowing historical heap reuse without modeling its lifetime and address
relationships would also be unsound.

An exact fix needs a new provenance analysis through memory: an
offset-preserving fixed point for pointer stores and loads, phis/selects,
arguments/returns and byte transfers. It must establish the possible objects
and byte slices of these loads before deciding whether reuse is needed.
Alternatively, induction would need a historical-heap model supporting
observed addresses and reuse. Both extend the mechanism beyond this draft;
implementation stops under the requested mechanism/scope boundary.

The requested full three-version, 60-second-per-task timing comparison was
not started after confirming these lost answers. No claim of no lost or
wrong answers across that corpus is made. The final IR census loaded all
6,529 task/property pairs with each binary
(19,587 loads), 60-second KILL timeouts, two processes, CPUs 75–79. Main flags
290, #1681 flags 806, and this draft flags 2,035, with zero loading errors.
There are 1,229 newly flagged pairs over #1681 and none turned off relative
to either baseline. An earlier draft flagged 2,055; its census is superseded.

Both requested clean `vereda` label halves completed under their
295-second KILL limits, after the final build, with no build in parallel:

```text
99% tests passed, 5 tests failed out of 2675
Total Test time (real) = 243.78 sec
99% tests passed, 5 tests failed out of 2674
Total Test time (real) = 271.71 sec
```

There are 5,349 selected tests: 5,331 passed, eight skipped, ten failed.
The failing files, each at both widths, are `kinduction_heap_field_false`,
`kinduction_heap_field_safe`, `kinduction_heap_push_false`,
`kinduction_heap_push_safe`, and `kinduction_heap_traversal`. The two safe
files lose their verdict; the false twins retain FAILED but gain the
forbidden unavailable-step diagnostic. Traversal retains UNKNOWN but its
reason changes from a historical-link load to observable address reuse.
All new tests pass. No existing expectation was relaxed.


## Deferred allocator ranges

Coalescing and splitting require a new range-vacancy mechanism. The current
heap summary maps a start to its largest freed extent and counts live
occupants only at that start. It cannot establish that two freed chunks are
adjacent, describe the allocator's intervening chunk metadata, or subtract a
live interior allocation from a larger free extent. Merely summing capacities
or allowing arbitrary interior starts would admit overlapping live objects.
An exact extension needs allocator-compatible chunk boundaries and splitting
rules, path-sensitive free intervals, and live-range exclusion over every
intersecting object. It must preserve provenance selection for interior
reuse and leave the current unobserved-address path unchanged. This draft stops before the new provenance mechanism and allocator-range
model; its pointer-byte observation and returned-slot reuse are not ready
for merging.

Follow-up issues: exact pointer-byte provenance through stored pointers without losing induction answers; exact allocator ranges for coalescing and splitting; exact dynamic caller-frame layouts and stack-slot reuse across different locals or call chains; native 32-bit execution where i386 syscalls are permitted.
