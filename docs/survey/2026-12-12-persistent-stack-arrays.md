# Persistent stack arrays in repeated-state proofs (#1082, part of #39)

The reproducer alternates between two unsigned words using a masked index.
The prepared function retains the array, its lifetime markers and a
`__vereda_uninitialised` call. Main refused the input alloca before
promotion and the walker only accepted global addresses. The looping twin
therefore gave UNKNOWN at unwind 8, even though both words and the index
return to their initial values every four steps.

## What can participate

Audit the original graph before optimisation can erase an undefined
operation. Repeat the array checks on the prepared graph to account for
rewritten GEPs and widened stores. Accept private, fixed-size entry arrays
of padding-free integers. Follow all pointer uses through GEPs, rejecting
escapes, volatile and atomic traffic, and unknown calls. The marker inserted
by preparation supplies no initialised bytes.

For constant indices, compute the exact byte offset. For a masked index,
possibly zero extended, the mask bounds the unsigned value. Check that the
index stays nonnegative as a signed GEP index, that each scaled addition
fits, that the base and strides guarantee alignment and that the last
possible slice fits the object. Nonnegative steps also bound intermediate
addresses. Globals still require constant offsets.

Each load requires coverage of its entire possible byte range by dominating
entry writes. A store contributes only bytes written at every possible
destination. Whole-array fills and copies from matching initialised constant
arrays also count. For a copy, check both pointer alignment promises
before preparation can replace it with a wider store. An unread tail may
remain unwritten. The
termination driver enables no uninitialised-read shadow even when given
`--ub-uninit-check`, so the same static obligation applies in both modes.

Without markers the allocation lives throughout the call. Otherwise a
single entry start must dominate all accesses and ends. Reject an end on
a cycle and any path from an end to an access. A return discards the frame
and cannot close a cycle with a visit in another invocation.

## Equality at the header

Collect the bytes covered by loop stores, including every possible masked
destination. Deduplicate by base object and offset. Resolve local addresses
from the current activation. Called functions can change globals, but
their private arrays cannot escape and their loads are initialised on each
call. Traverse the same reachable callee blocks as the audit. Untouched
persistent bytes cannot change. The existing saved-state and checked
arithmetic comparisons both consume the resulting byte vector.

The safe twin keeps the first word fixed. The index repeats after two
steps while the second word has changed to zero. Comparing only registers
or only the first selected destination would allow a spurious cycle.
Separate IR tests exercise constant aggregate initialisation in a callee,
an unsupported source alignment promise, a one-byte gap in coverage and
a lifetime restart on the back edge.

Against main, 60 tasks gave 74 verdict pairs. Seven UNKNOWN results
became FALSE_TERMINATION across the two new looping cases. All 67 other
verdicts were unchanged.

Follow-up issues: #1757 (initialisation across branch joins), #1758 (index bounds beyond constant masks, dropped masks and sext indices).
