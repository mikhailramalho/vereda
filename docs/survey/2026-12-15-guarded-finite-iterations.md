# Guarded finite tails within the existing bound schedule — issue 1742

## General rule

Compared with main, an incremental walk may finish a proven-finite loop in
its current step when its whole run, including the final header test, fits
strictly before the driver's next scheduled bound. Main cuts a loop with
symbolic claims at its current bound even when SCEV proves that maximum.

The driver already skips toward a doubled bound for finite cuts, rounds onto
the configured k-step sequence, and preserves its last configured bound.
`nextDoublingBound` shares that calculation between the driver and walker.
It returns zero when no later configured bound remains. There is no new
CLI switch or scheduling constant.

Let the constant SCEV maximum backedge count be m, the current header index
be i, and the next scheduled bound be h. An ordinary iteration is permitted
when i <= m and m < h. This compares the original APInt maximum directly
with h without narrowing the count. The header indices are absolute within
this loop invocation, including after resume. For example, a forty-round
loop cannot finish at bound fifteen when the next bound is thirty-one.
The next bound is recomputed after resume.

A maximum authorizes execution, never an assumed exit. Every visited header,
body, defined call, assertion, assumption and memory operation keeps its
original path guard and checks. This permission applies to every property,
including default-property assertions: the additional iterations retain
all checks, so selecting a different property needs no separate restriction.
A continuation beyond the proven maximum uses the ordinary cut, checkpoint
and unwinding machinery. Nested loops and callees keep their own cuts, and
existing path-cut provenance prevents a stopped inner path from certifying
that an outer loop finished.

Explicit global unwind remains nonincremental. Explicit per-loop and active
pragma bounds keep their existing policy. Candidate-collecting induction
bases stay aligned with the step bounds, and induction hypotheses are not
extended. A first-bound-only incremental run has no next window and retains
its cut. The finite permission neither consults nor consumes the existing
folding allowance; folding and nonincremental feasibility queries retain
their separate policies.

The bound limits header traversal, not instructions, memory or time inside
a round or callee. A legal round can still be expensive. In particular,
a type-range maximum does not justify finishing an arbitrarily large loop
before returning to the solver. Iteration indices in checkpoints and traces
use unsigned; exceeding that representation returns unsupported/UNKNOWN
instead of wrapping into an earlier index. That check proves no property.

## Regressions

The safe and false C twins retain their symbolic early exit, defined helper
calls, and symbolic intermediate square claim. The false twin reaches round
fifteen for nondeterministic value seven; the safe twin keeps its claims
true. Their expectations now require bound fifteen and exclude bound
thirty-one. Main needs a further bound for these symbolic tails.

The C++ unit disables folding and uses the ordinary doubled progression.
It checks that a maximum at the next bound still cuts, then resumes at a
bound whose next bound admits the final header test. It retains earlier
and late failures, defined callees, finite nesting, a live cut inside a
callee, hard local bounds, default-property assertions and
candidate-collecting base walks. Larger runs exercise the same scheduling
rule with defined callees. A symbolic trip count constrained by an
assumption keeps its ordinary cut until a sufficient ordinary bound.

Existing default-property regressions now expect the earlier completion
bounds and SMT dumps. Diagnostic location coverage keeps a first-bound cut;
the locationless IR loop has three rounds so its final header is outside
that first window. Deferral and prefix-summary coverage use candidate-collecting
induction bases, whose bounds remain aligned with induction and therefore
still exercise those mechanisms. The same source assertion may receive a
different claim number when a finite continuation avoids an intermediate cut;
the resumed-solver test now checks the number emitted for that assertion.

The two incremental preprocessing tests are identical to main, including
their nonvolatile loop bounds. Their original resume expectations still
exercise preprocessing. The witness-input regressions remain unchanged.

## Named combinations sample

The earlier sample contains the 25 ILP32 inputs
pals_lcr.N.1.ufo.BOUNDED-2N.pals plus Problem12_labelLL, with N from four
through eight and LL in 01, 02, 04, 05 and 09. That earlier measurement
found FALSE_REACH at assert.assertion.1, with final traced i2 equal to
2N minus one and two unchecked properties. Answers agreed with main's
explicit local-depth controls (global unwind one, main1's loop bound
2N plus one). The combined programs, dispatcher, property files and original
path guards remained intact. Those combinations were not rerun for the
second-review corrections; benchmark witnesses were not independently replayed.

## Validation

The configured LLVM 23 build succeeds. The final targeted ctest run reports
`100% tests passed, 0 tests failed out of 143`, covering `guarded_finite`, all
`incremental_*` tests and the related dump, location, nonnull, multi-property
and summary-prefix regressions updated for the new schedule.

The review's sixteen-twin matrix was rerun against PR and main at both widths,
with and without k-induction (128 runs). Each binary returned 32 FAILED and
30 SUCCESSFUL results. The unbounded safe twin exhausted the execution
deadline at both widths without induction, on both binaries; induction proved
it safe. No false twin became SUCCESSFUL and no FAILED answer was lost.
Forty-round unreach-call twins finish at bound thirty-one rather than main's
forty-one. A matching default-property assertion counterexample finishes at
bound thirty-two rather than main's forty-one, at both widths.

Native ASan+UBSan checks cover the twins, preprocessing programs, changed
regression fixtures and the default-property counterexample. Safe cases exit
normally and error cases reach the expected failing check. The nonnull
fixture produces its intended UBSan nonnull diagnostic. Leak detection is
disabled because the sandbox prevents LeakSanitizer's process inspection.
Across the full-suite chunks, the remaining selection and corrected reruns,
all 6,721 labeled tests are accounted for: 6,470 passed, 251 skipped and no
remaining failures. Native helper reruns pass with only verifier execution
capped. The pointer-witness helper now uses the same conditional qemu-i386
fallback as other helpers when the sandbox rejects native ILP32 execution
with SIGSYS. Ordinary native execution and CI behavior retain their existing
path. Detailed results and execution limits are recorded in `REPORT.md`.

Follow-up issues: #1906.
