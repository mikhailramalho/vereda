# A continue branch that repeats the loop state (#1315)

The program of #1315 (PR #1316's `ranking_refuted_candidates_false.c`) runs
`while (x < y) { if (nondet) continue; else y--; unsigned t = a; ... }`. When
the nondet always picks `continue`, the loop never ends, and native runs under
ASan and UBSan confirm it, but Vereda answered UNKNOWN at any bound: the
repeated loop-header state check (`recurrentVisit` in the walker) never made a
claim, so only the unwinding assertion failed.

Two audits kept the function out of that check, each enough on its own.

First, loop-simplify turns a loop with several back edges, where one of them
brings a header phi back unchanged (here `continue` keeps `y`, `a`, ...), into
two nested loops (`separateNestedLoop`). The walker admits only one loop with
no inner loop, because the state of an inner loop's header leaves out the
values the outer loop holds. `joinLatches` in `ir/load.cpp` now joins the back
edges of the audited entry function's loops in one latch block before
loop-simplify runs, as loop-simplify itself does when it does not nest, so the
source loop stays one loop. The change only reshapes the CFG, and only in a
function already marked `vereda.recurrent.registers`, which is set under the
termination property alone.

Second, `t` is declared in the loop body, so clang ends its lifetime at the
end of every iteration and starts it again at the next. The input audit
rejected any alloca a `lifetime.end` could reach, which every block-scope
local in a loop is. That check only needs every load to read a value stored
since the latest `lifetime.start`, and no store to find the slot dead:
promotion then gives each load exactly the value it reads. `liveWhenAccessed`
checks this with a forward must-dataflow over three states (dead, live,
written), meeting at joins to the weakest. It accepts the local that every iteration
writes before reading, and it
rejects a slot read after a restart but before a new store, where promotion
would hand the load the stale value (`writtenBeforeRead` only asks for a
dominating store, which a store before the restart satisfies).

Results. The reproducer now gives FALSE_TERMINATION with its own flags
(`--property termination --max-k-step 2`, both -m32 and -m64) and with
`--property-file termination.prp --unwind 8`. Over the 577 runs of every test
whose RUN line asks for termination (363 files), the SV-COMP answer did not
change in any run but the new test's (UNKNOWN to FALSE_TERMINATION in both
widths); total wall time 99.6 s before, 99.3 s after. Probes: a continue loop
with no block-scope local, and a block-scope local with no continue, each
went from UNKNOWN to FALSE_TERMINATION; a loop whose state has no short cycle
stays UNKNOWN.

Tests: `tests/vereda/nontermination_continue_repeat_false.c` (both gaps,
checked natively: with the nondet always 1 it runs until killed, with 0 it
ends) and `tests/vereda/nontermination_restarted_local_unknown.ll` (a load
after a restart that promotion would answer with the stale 0 must stay
UNKNOWN).

Follow-up issues: none. PR #1316's `ranking_refuted_candidates_false.c` can
expect `^FALSE_TERMINATION$` once both land.
