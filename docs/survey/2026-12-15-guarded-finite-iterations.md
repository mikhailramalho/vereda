# Guarded finite iterations with shared work accounting — issue 1742

A small proven maximum can authorize more ordinary guarded iterations before
solving the current incremental bound. It cannot discharge an unwinding check.
This change implements that permission for incremental unreach-call base walks.

## Cause and permission

The earlier combinations survey correctly identified two obstacles. The existing
folding permission requires both an unchanged continuation guard and no new open
claim. An assertion helper can add a symbolic claim and abort its failing path,
changing the continuation guard even when the loop counter is constant. Removing
only the open-claim condition does not visit the last round reliably.

The new permission uses ScalarEvolution's constant maximum backedge-taken count,
including symbolic early exits. The maximum must be at most 64. Each granted
header visit must remain within that proven maximum and below the existing
largest permitted depth. Defined callees are allowed. The ordinary walker still
executes every header, body, call, assertion, assumption and memory operation,
using its original path guards. No state is summarized or assumed to exit on the
strength of the maximum. Induction, other properties, closed loops and explicit
per-loop bounds keep their existing policy. Explicit fixed global unwinds use
the nonincremental walk and do not receive this permission.

## Accounting

All extra iterations share the existing extra-iteration counter, initially the
bounded-unroll allowance, at most 1,024. Each extension consumes one iteration
before its region runs. A suspended call resumes the same iteration and does
not charge it again. A nested extra iteration consumes another unit.

The new permission also requires remaining instruction allowance, initially
262,144. These are scheduling limits, not proof thresholds or estimates of
execution time. The 64-backedge limit admits the requested 8–16-round family;
the larger shared counters admit calls and several finite loops while bounding
the number of additional permissions issued.

An active iteration flag lives in each loop's frame state. Instruction traversal
checks the current frame and suspended callers. If any owns an extra iteration,
each visited IR instruction consumes at most one remaining instruction unit.
PHIs count once, debug records do not count. Overlapping outer and inner regions
do not multiply instruction charges. Work in a resumed caller's block and in
defined callees therefore consumes the same allowance. Both counters survive
incremental resume; replayed work also consumes allowance rather than refunding
it from a checkpoint. A fresh walker starts with fresh counters.

This is a soft work limit. A granted round finishes even if its instructions or
callees exhaust it. Further guarded extensions then use the ordinary legal cut,
checkpoint and unwind path. Nested loops can themselves cut; those cuts remain
obligations and prevent an outer loop being marked finished merely because no
path returned. The older folding-only permission remains unchanged, including
its own eligibility and iteration cap; its executed extra-round instructions
also consume the new permission's work allowance. This is not a strict bound
on total IR, analysis work, memory, solver work, or the cost of one callee.

## Regression evidence

The safe and false C twins have a symbolic early exit, defined helper calls, and
an intermediate claim that a bounded integer square cannot equal two. The claim
stays symbolic in the walker and its failing helper path stops returning. The
false twin fails at round 15 with the nondeterministic value seven; the safe twin
keeps every claim true. Each runs at both pointer widths with summaries disabled.
On main both return their correct verdict at bounds 1, 3, 7, 15, 17. With this
change each returns the same verdict at bound 1. Both versions remain UNKNOWN
when explicitly limited to the first incremental bound, which disables the
extra allowance. That walk retains two checks, including the symbolic claim.
The false twin additionally checks the printed last-round trace.

The C++ regression checks both widths directly against the solver: an earlier
failure remains satisfiable, a last-round target appears only when reached,
and a live cut never becomes completion evidence. Cases include defined
callees, nested loops, instruction exhaustion within a callee, a cut inside a
callee, shared nested iteration exhaustion, the largest permitted depth,
resume without refilling work, and a hard per-loop bound. A nested boundary pair uses 189 and 190 instruction
units: 21 initial inner instructions and three 56-instruction extra outer rounds
consume 189; the exiting header needs one unit left to receive permission. The
189-unit case keeps a cut, while 190 completes. Charging overlapping inner work
twice would fail the completing case. Larger ordinary
bounds still reach the target after the allowance is exhausted.

Both C twins compile with clang 21 and ASan plus UBSan at both widths. Native
64-bit runs give the expected safe exit and the false twin's reach-error exit,
with no sanitizer findings. Leak detection is disabled because the execution
sandbox traces processes. Native 32-bit execution is blocked by SIGSYS, including
an unsanitized empty main control. The same sanitized 32-bit binaries give the
expected exits under qemu-i386, with no sanitizer findings. This supplements
verification but does not fulfill native 32-bit validation on this host. Clang
23 supplies the verifier frontend; its installed runtime lacks 32-bit ASan.

## Named combinations sample

The full sample is the 25 ILP32 inputs
`pals_lcr.N.1.ufo.BOUNDED-2N.pals+Problem12_labelLL` with N from 4 through 8 and
LL in 01, 02, 04, 05, 09. Compare main's supplied binary `7f8bbd88a` and the
changed binary with the original unreach-call property and normal defaults.
All 25 changed runs return FALSE_REACH at bound 1, with the final traced i2 equal
to 2N−1 and the failed property `assert.assertion.1`. The other branch remains
cut: one property is reported unchecked. Problem12's bound never advances.

All 25 main first-bound controls (`--max-k-step 1 --k-step 2`) are UNKNOWN
with a main1 cut. All 25 ordinary main runs reach the external 12-second run limit without a
verdict. As a depth control, all 25 main runs with global unwind 1 and local
`main1:0:2N+1` return the same FALSE_REACH verdict. These controls preserve the
combined program and its dispatcher. No wrong answer or lost answer was observed;
the bounded ordinary main runs alone cannot establish its eventual verdict.
No timing conclusion is drawn. Witness files were not independently replayed.

## Suite validation

The final targeted run reports `100% tests passed, 0 tests failed out of 3`.
Two existing preprocessing regressions retain their intended resume coverage by
using a volatile local cap: SCEV no longer proves their five-round maximum,
while the actual loop and checks remain. Their final targeted run reports
`100% tests passed, 0 tests failed out of 2`.

Both required vereda-label halves reach 3,269 of 3,270 registrations before the
external suite limit. Half one has 3,154 passed, 112 skipped and three failures;
half two has 3,158 passed, 110 skipped and one failure. Neither prints a final
percentage summary before being stopped. The unfinished registrations are the
existing FUTURE accumulator-summary case at 32 and 64 bits, which uses the All
property and does not receive the new permission. Of the completed failures,
two are the corrected resume-marker expectations above and two are native ASan
executables inheriting the verifier address-space cap. Exempting those native
executables resolves both: source-invariants reports `100% tests passed, 0 tests
failed out of 1`, and guarded witness-predicate validation exits zero while its
verifier frontend remains capped. No completed case loses a correct verdict.

Follow-up issues: native 32-bit sanitizer validation on a host allowing the 32-bit syscall ABI; strict resumable instruction accounting inside a granted round; independent progress on blocked claims as tracked by issue 1415.
