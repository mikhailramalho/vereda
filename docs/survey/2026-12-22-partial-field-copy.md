# Reuse matching fields across whole-object copies

The solver time for vereda/struct_fields_copy_return in #2311 changed
from 0.007 to 1.374 seconds between Tests runs 49624236491 and
51153171423. The first jump occurred at #2229. The old layout ordered
the second observed global below the first. The program requires the
opposite order with a 4096-byte gap, so the earlier proof was vacuous.
The current layout admits that gap. Preserve this behavior.

The test transfers a pointer through three copies. Instrumenting the
copy routine showed the last source has separate fields at byte offsets
0 and 8, but the destination has only the first. The pointer field is
the same width and position on both sides. Falling back to a complete
byte copy hid its array behind 128 stores. Optimizing only copies with
identical field lists left solver time around one second.

For complete arrays of equal stride in distinct objects, transfer each
matching field using the existing column copy. Read and write the
remaining byte offsets through the ordinary field mapping, including
padding and fields split on only one side. The gap loop uses the same
MaxBytes ceiling as the byte fallback. Overlapping ranges keep the
snapshot path. Matching complete partitions still try the backing
array copy first.

Three paired runs of main 0bfedf554 and the change on CPUs 18–19 proved
all five assertions. Median verifier time fell from 1.078 to 0.013
seconds, median solver time from 1.062 to below the displayed millisecond,
and peak memory from 60 to 38 MB. All 145 selected field, copy, padding
and provenance regressions passed. Suppressing the gap writes made
the new positive regression fail at both widths. The negative twin
checks that the copied field retains its original value.

Follow-up issues: #2311.
