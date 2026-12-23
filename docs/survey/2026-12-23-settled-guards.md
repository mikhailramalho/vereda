# Removing constant sanitizer branches after overflow settling

Both nr3 and nr5 under no-overflow retain constant true sanitizer branches
in the outer loop header and the inner latch. The former hides the trip
count and the latter is an extra exit to a bare unreachable block. On nr3,
removing both dead edges in prepared IR and joining the header with its
continuation allowed the tile summary and k-induction proof at bound seven.
The expected gain is two tasks. Only branches with literal conditions are
eligible. A live unreachable can be a checked event.

## How the default incremental run differs

Eliminating the two constant branches alone exposes the outer array summary.
The default run still unwinds the last scan. It has no overflow checks,
but the closed-graph suffix pass rejects the declaration inserted by Vereda
to keep LLVM from folding uninitialised array reads. This declaration is
a no-op in the walker. Admit its void, one-pointer signature while still
inspecting the body of any definition.

After suffix pruning, the walker resumes from inside the outer loop.
A frame or span proof requires its entry, so this permanently loses the
summary if the initial bound was too small for the inner loop. When this
is the reason to defer a proof and the bound can grow, allow a fresh walk
to retry it. Any earlier checkpoint remains usable. The cost is replaying
some prefixes at small bounds. Per-loop limits are unchanged and all
nonconstant sanitizer checks survive.

## Validation

The 95-row comparison uses f6655fb9b and this branch independently of the
periodic updates work, with 60 seconds and a 4 GiB address-space limit per
task. The baseline timed out on both nr3 and nr5 at bound 8191. Both now
finish at bound 7 by complete base unwinding, in 0.30 and 0.32 seconds
including compilation. The walk records three checks at that bound.

The correct count rose from 67 to 69, including the same expected FALSE.
Neither run reported a wrong verdict. Summed task wall time fell from
1745.13 to 1610.90 seconds under concurrent load. A separate one-dimensional
loop proves with a safe product and reports overflow with an unsafe one.
An independent nested loop with a check-free volatile accumulation suffix
also proves at bound 7 on both ILP32 and LP64.

The vereda CTest selection for array, summary, tile, nested, frame, overflow
and ubsan had 924 passes, 22 skips and no failures. Four missing native
test executables were built and rerun separately.

Follow-up issues: none
