# Havoc only the reached prefix of a loop's arrays (#378)

`anyIteration` (`src/walker/walker.cpp`) gave every object a loop may write
fresh contents, so a byte no earlier iteration could reach lost its entry
value. Now, when every write in the loop is a direct store whose address is
an affine recurrence of the loop with a positive constant step at least the
store's size, the walker picks one iteration number k, bounded by SCEV's
symbolic maximum backedge count (and, in `iterateRest`, by the iterations
already walked). The stores before iteration k lie in [start, start + step·k),
so only those bytes are havocked; the rest keep their entry values. Affine
header phis are evaluated at the same k. Endpoints are computed in 128 bits
and whole-object havoc is chosen whenever they may wrap. No signed-overflow
assumption is added: the loader still strips nsw, nuw and GEP no-wrap flags.
Calls, atomics, allocations, pointer roots other than allocas and globals,
non-affine addresses, and functions with `llvm.assume` keep the old policy,
as does a range the memory encoding cannot express.

## Measurements

152 SV-COMP termination tasks (bound 8) plus the six new tests at both
widths (bound 4), two runs per binary in opposite orders, 30 s: no SV-COMP
verdict changed (115 TRUE, 35 UNKNOWN, 2 timeouts on both), and CPU was equal
(196.5 s against 196.7 s). The three `termination_prefix_*_safe.c` tests gain
TRUE at both widths; their false counterparts stay UNKNOWN, since Vereda does
not prove non-termination yet.

Possible follow-ups, not measured to pay: symbolic prefix ranges for
shifted-element and field objects, descending or wider recurrences, and
pointer roots loaded from memory.
