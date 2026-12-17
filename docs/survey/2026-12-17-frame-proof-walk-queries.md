# Walk-time queries in the array frame proof (#1600)

## Cause

In the default SV-COMP mode (`--incremental-bmc --k-induction`), the
usb-storage task ran out of its 8 GB address space during its first walk.
A heap profile of that walk put 10.8 of 11.3 GB in one solver call made
by the walk itself: the frame proof of an array loop summary (#1807),
asking whether the entry guard settles the object a callee's first store
writes. Both loops it tried were in the printf model (vsnprintf and its
string helper), whose buffer pointer came from an uninitialised pointer.
Such a pointer is a choice among every exposed object, so the query was a
reachability check of the whole path so far together with the address
layout of hundreds of objects. Bitwuzla bit-blasted it until memory ran
out.

The answer could not have been used. For the first loop the store offset
was not constant, and for the second neither side of the choice was a
constant object, so the proof gave up after the queries either way. The
first of these queries took 14 s; the second never finished.

## Fix

The frame proof now checks the store offset before it asks, and asks about
a choice only when one of its sides is a constant object. Whenever it
skips a query, the summary would have been refused after the query
anyway, so the same loops are summarised and the formula is unchanged.

## Measurements

Default flags with the unreach-call property, one run at a time with an
8 GB address-space limit. The 900 s runs gave the same walk numbers as the
60 s runs.

| Task | Version | Walk | Walk peak | End |
|---|---|---:|---:|---|
| usb-storage | main | none (out of memory) | 7.0 GB | out of memory at 85–95 s |
| usb-storage | fix | 8.4–9.8 s | 0.73 GB | out of memory in the k = 1 solve at 70 s (7.2 GB) |
| zr36016 | main | 1.2 s | 0.14 GB | k = 1 solve still running at 60 and 900 s |
| zr36016 | fix | 1.3 s | 0.14 GB | k = 1 solve still running at 60 and 900 s |

Usb-storage now reaches the solver: its k = 1 base query has 52 checks and
284 symbols, and Bitwuzla runs out of memory bit-blasting it. That
remaining cost, and zr36016's, is the base solve this issue describes, not
the walk.

On 30 ldv-linux-3.4-simple tasks (every tenth task file, 60 s each),
both versions gave the same verdicts: 26 TRUE and 4 timeouts. Total time
was 255.7 s with the fix and 250.5 s on main; the difference is within
the noise of these short runs.

The new tests `summary_frame_choice_{safe,false}` and
`summary_frame_offset_{safe,false}` reach the two skipped queries, at
both pointer widths, and keep their verdicts, checked natively under
AddressSanitizer and UndefinedBehaviorSanitizer for every input choice.

Follow-up issues: none
