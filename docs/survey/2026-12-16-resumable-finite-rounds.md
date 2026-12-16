# Checking other paths during a finite round (#1906)

The finite-window rule from #1742 can finish a loop inside one bound,
but one execution of its body can itself be large. A checkpoint at a
back edge would still wait for the entire body. Instead, a finite round
and its defined callees share a count of walked IR instructions. The
driver starts with 4,096 instructions to leave ordinary short rounds
alone. The allowance doubles on each same-bound retry to amortize
repeated visits to sibling paths. This is a scheduling choice. The
maximum trip count, user bounds and folding allowance keep their existing
meanings.

At a pause the walker saves the next instruction before its debug records,
along with the active call stack, region frames, guard, memory and encoder
facts. The current path contributes no successor until resumed. Pending
arrivals from other predecessors still run, so an independent arm can
reach a check beyond the paused call. The temporary suffix uses the
existing solver scope and layout rollback. Resuming also restores the
claim count, folding allowance, locale, formatted integer history and
incomplete-check diagnostic. The suffix is then walked again with the
missing arrivals included.

A pause differs from an ordinary unwinding cut. The driver asks only
about program violations. A failure is reported with its guarded trace.
With no such failure, even if the solver was inconclusive, the driver
resumes at the same bound. A complete walk still decides safety and
whether to deepen. The existing first-checkpoint rule keeps any earlier
unwind checkpoint. Inline exit handling and summaries remain atomic.
This scheduling applies to retained single-property incremental safety
walks. Induction, termination, threaded walks, formula dumps, fresh
solvers and complete multi-property reports keep the ordinary schedule.

The guarded finite unit uses a 64-instruction allowance, including a
defined callee and a nested loop. Before completion it checks the earlier
failure is present and the loop exit is absent. The C tests use a single
straight-line helper with 2,048 volatile increments. The safe case checks
the sibling and resumed states together. The late failure depends on the
final count. The independent failure must be reported at the pause before
another resume. All three run at both pointer widths.
