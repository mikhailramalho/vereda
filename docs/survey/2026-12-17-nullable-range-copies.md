# Keep symbolic copies into fresh allocations separate

Part of #1548. The LP64 no-overflow run of coreutils comm_3args_ok
exhausted 4 GiB even earlier than in the original report. On main the
incremental walk failed at bound 1 and the induction base at bound 3.

## What grows

Temporary tracing found two destinations for a copy into the successful
result of malloc inside realloc. One was the fresh allocation, the other
object zero. The first such copy had 64 possible sources. A symbolic
destination prevents the new object from getting a separate array and
wraps the shared bytes and provenance in copy lambdas. The next read of
an unrelated buffer can then expand those copies at a new symbolic offset.
Repeating this across several copies multiplies the read indices.

Removing the getopt exchange in a diagnostic build still exhausted memory
in both modes. Sampling found expensive solver calls inside the array frame
proof for quotearg_buffer_restyled. Disabling array summaries for diagnosis
let the induction walk reach bound 5 before exhausting memory. The
incremental walk with summaries disabled reached bound 3 and grew to
3.6 million builder nodes, 383,455 lambda reductions and 1,321,260
array/index pairs visited for constraints before failing. These counts
describe the diagnostic run only. Neither option change is part of the fix.

## Change

Apply the same null-arm elimination used by byte reads and writes to
symbolic-length copies and fills before deciding which arrays to update.
This retains choices between different non-null pointers. A zero-length
operation preserves all bytes. At positive length the original pointer
operands still undergo dereference checks before the memory effect, and
a null operand gives no defined copy or fill. The result pointer returned
by a library call is unchanged. This also leaves the pre-copy snapshot for
overlapping moves intact.

## Measurements

Paired runs against 7d0486e38 used a 300 s timeout and a 4 GiB address-space
limit. Times are single observations in seconds. MB are verifier-reported
peak resident memory at the indicated stage.

| Case | Main | With the change |
|---|---|---|
| comm incremental BMC | Bound 1 walk exhausted memory at 118.82 s, 3196 MB | Bound 1 walk finished in 75.506 s at 1416 MB, solve still running at 300 s |
| comm k-induction | Bound 3 walk exhausted memory at 107.52 s, 3063 MB | Bound 3 walk exhausted memory at 200.10 s, 3130 MB |
| symbolic_copy_fresh walk | 3.541 s, 714 MB | 0.010 s, 39 MB |
| symbolic_copy_fresh solve | 38.081 s, 982 MB | 0.240 s, 47 MB |

Neither mode gave a verdict on comm. The induction run took longer to
reach the same failure. The isolated test proves the same assertion in
41.95 s versus 0.50 s wall time. It copies from a single buffer at
independent symbolic offsets to 16 fresh allocations. Changing the
expected byte from 7 to 8 produced a counterexample.

The two nullable tests exercise both pointer widths. One checks the
contents of the selected and untouched allocations. The other still
reports a null destination on allocation failure. The two positive
programs also passed native address and undefined-behaviour sanitizer
runs at lengths 1 and 4096. The focused CTest run passed all 93 cases,
including null and zero-length operations, overlapping moves, copied
pointers, uninitialised bytes, realloc and the comm controls.

Follow-up issues: #1548
