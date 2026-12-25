# Compact dense initialization in an induction prefix

When a completed loop precedes the selected induction header, exact replay
can allocate one symbol per input plus the known bytes for each store. A
nested loop can exhaust the retained storage budget before the step even
reaches the selected header.

For a sequence of independent, full-width integer inputs, the exact image
of one mandatory contiguous stream is arbitrary bytes over its footprint.
The proof starts at the store width. At each enclosing loop the stride must
equal the span covered inside it, the store or inner loop must dominate
the latch, and the exact count must fit the pointer width after scaling.
The address left after peeling these recurrences must be invariant. The
walker checks its destination, extent and alignment and applies integer
havoc to just this interval. Overlapping streams remain independent at
each byte because no read observes an intermediate value. A repeated input,
conditional store, intervening load or additional call keeps the old walk.

The prefix shares the normal summary's scalar exit evaluation. Base checks,
input traces and the selected transition are unchanged. Neither the storage
budget nor the schedule changes.

## Measurements

Release build against a28b68f2, LLVM 23, Bitwuzla. The SV tasks used
vereda-wrapper.py with the unreach-call property, ILP32, incremental BMC
and k-induction. Each local run had a 60 second measurement limit.

| array-multidimensional | First step on main | First step with ranges | End result on both |
| --- | --- | --- | --- |
| max-2-u | Storage exhausted | 1 ms, 3 symbols | No verdict while building bound 1501 |
| add-2-n-u | Storage exhausted | 2 ms, 2 symbols | Base proof at bound 1001 |

Both steps now reach the solver and are inconclusive. For add-2-n-u one
run took 2.15 s and 76 MB on main versus 1.37 s and 68 MB with ranges.
Timing varied under concurrent builds.

The partial-array regression initializes 50 rows of 512 integers and keeps
a sentinel in the remaining row. On ILP32 main exhausted the step budget
and gave UNKNOWN at bound 513 with a peak of 155 MB. The new walk proves
the program at bound 1 with a peak of 43 MB. On LP64 it also proves at
bound 1. Its unsafe twin compares two independently written elements only
after the first iteration. Both builds find the violation on both targets.

The ILP32 violation witnesses differed only in the UUID. Six additional
local variants on ILP32 kept their verdicts. A failure inside the initializer
was still reported. A skipped element, a conditional store, descending
indices, a value shared across iterations and a masked input all remained
UNKNOWN at bound 513 on both builds.

Follow-up issues: none
