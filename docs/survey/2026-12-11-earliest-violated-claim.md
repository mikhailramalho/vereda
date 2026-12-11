# Report the violated claim the model reaches first

Recorded 2026-12-11. Fixes #1391, a follow-up of #1376.

## Before

In single-property mode `solver::decide` and `decideNonIncremental` solve the
claims in the order the walk created them and report the first satisfiable
one. A claim belongs to a site (an instruction, a loop, a return): every later
arrival there ORs into it. So a claim made at a safe first arrival is solved
before the claims of code that runs between that arrival and a later,
violating one, and the run its model describes can violate one of those
first. The verdict then names the wrong property, and the counterexample runs
past the first violation.

Reproducer (`tests/vereda/earliest_claim_deref.c`): `dispose` frees its
argument, first a null pointer, then `&object`; between the two calls the
program reads `array[2]`. The free claim is made at the first call, so it is
solved first, and main at 4efb5fc4 answered FALSE_FREE. The run reads out of
bounds first: clang's UBSan stops at that read. On the `loop` driver task of
#1376 (`ldv-linux-3.0/module_get_put-drivers-block-loop.ko.cil.out.i`) main
reported `blk_cleanup_queue.memory-leak.1`, whose violating arrival in
`loop_free` comes after earlier losses on the same run.

## Change

Once a claim is satisfiable, `witness::firstViolation` walks the trace in
order and returns the first claim whose step the model reaches and whose own
term the model satisfies; it stops at the solved claim's first reached step.
The verdict, the counterexample and the witness all use that claim. The
counterexample printer walks the trace the same way and stops at the
reported claim's first reached step, so it now ends at the earliest
violation.

The claim's own term is checked, not only the step's guard: a deferred leak's
step keeps its arrival's guard while the claim gets the exit's points-to graph,
and under k-induction an assumed iteration's violation is in the trace but not
in the claim. Checking the claim's term first also keeps the cost down: the
model's value of a claim is read once, and most claims are not violated, so
their steps are skipped without reading their guards.

The selection runs only in the assertion phase, so an unwinding claim is
never picked in place of an assertion, and in the unwinding phase the claim
reported is still the first in creation order: under incremental BMC that
claim gives the next bound (`unwindsAt`), and every unwinding claim reports
the same property. `--multi-property` is unchanged: it solves every claim and
names the first in creation order, as before. Both solver paths call the same
hook; the non-incremental one after its binary search for the lowest failing
group. In `decide` every claim before the solved one was proven to hold, so
the claim selected always comes after it; in `decideNonIncremental` an
unknown answer in the binary search can leave earlier claims unchecked, and
the selection may then pick one of them, which the model violates all the
same.

## Limits

A step in a summarised array loop counts at the model's own symbolic index,
as in the counterexample; an earlier iteration that violates another claim
is not found, because the model does not satisfy that claim at its index.

## Results

New tests in `tests/vereda`, each run with incremental BMC, with `--unwind 2`
(the non-incremental solver path) and, for the failing ones, with
`--incremental-solver`:

- `earliest_claim_deref.c`: FALSE_DEREF at the `array[2]` read (main:
  FALSE_FREE). UBSan: "index 2 out of bounds" at the same line, before any free.
- `earliest_claim_site.c`: peek's claim is solved first; the run violates
  get's per-site claim first, which is reported (main: peek's). UBSan with
  x = 1: out of bounds in `get`.
- `earliest_claim_free.c`: the invalid free is first on every run and stays
  reported. ASan with x = 1 and x = 0: "attempting free on address which was
  not malloc()-ed" at the first, resp. second, call.
- `earliest_claim_safe.c`: no violation, VERIFICATION SUCCESSFUL; ASan and
  UBSan are clean for x = 0 and x = 1.

The `loop` driver task now reports `kfree.memory-leak.1` (line 7550), which
the #1376 diagnosis names as the true first loss on that run, instead of
`blk_cleanup_queue.memory-leak.1`.

`ctest -L vereda` passes in both halves (2086 + 2086 tests), and so do the
122 imported tests whose name has free, leak or deref.
