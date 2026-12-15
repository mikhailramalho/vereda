# Guarded finite tails within the existing bound schedule — issue 1742

## General rule

An incremental unreach-call walk may finish a proven-finite loop tail within
its current bound step when the remaining header visits fit the driver's
existing next-bound window. This replaces the fixed finite-loop limits of
64 backedges, 1,024 shared extra iterations and 262,144 instructions. The
ownership flags, instruction charging and finite-loop allowance accounting
are removed.

The driver already skips toward a doubled bound for finite cuts, rounds onto
the configured k-step sequence, and preserves its last configured bound.
`nextDoublingBound` now supplies that same calculation both to the driver's
existing progression and to the walker. It returns zero when no later
configured bound remains. There is no new CLI switch or scheduling constant.

Let the constant SCEV maximum backedge count be m, the current header index be
i, and the existing next-bound window be h. Another ordinary iteration is
permitted when i is at most m and the remaining m minus i plus one header
visits fit h. Including the final header test matters. The implementation
compares the original APInt with i plus h, without narrowing the proven count.
The window is recomputed from the current bound after resume; it is not a
shared allowance and nothing is charged or replenished.

A maximum authorizes execution, never an assumed exit. Every visited header,
body, defined call, assertion, assumption and memory operation keeps its
original path guard. A continuation beyond the proven maximum uses the
ordinary cut, checkpoint and unwinding machinery. Nested loops and callees
keep their own cuts, and existing path-cut provenance prevents a stopped
inner path from certifying that an outer loop finished.

Explicit global unwind remains nonincremental. Explicit per-loop and active
pragma bounds keep their existing policy. Candidate-collecting induction
bases stay aligned with the step bounds; induction and other properties are
outside this permission. A first-bound-only incremental run has no next
window and retains its cut. The finite permission neither consults nor
consumes the pre-existing folding allowance. The older folding and
nonincremental feasibility-query policies remain separate.

This bounds extra header traversal by an existing bound window, not the
instructions, memory or time inside a round or callee. A legal round can
still be expensive. Iteration indices in checkpoints and traces use unsigned;
an input exceeding that representation returns unsupported/UNKNOWN instead
of wrapping into an earlier index. That check proves no program property.

## Why completing every finite maximum was rejected

A constant maximum can come from the counter's type range rather than a
small reachable interval. Completing every such maximum postponed the normal
solver phase in tail_forward_both_arms_false, despite its input assumptions
allowing only a short counterexample. Testing guard feasibility before every
extension fixed that example but pulled deliberately hard prefix claims into
new queries in solver_a1_false and solver_a7b_false. Both exhausted the test
runner's memory limit. Those extra queries are absent from the final rule.
The existing bound progression now decides when larger tails get another
solver phase; no size or work heuristic substitutes for it.

## Regressions

The safe and false C twins retain their symbolic early exit, defined helper
calls, and symbolic intermediate square claim. The false twin reaches round
fifteen for the nondeterministic value seven; the safe twin keeps its claims
true. Both pointer widths now finish through bounds one, three and seven.
The main binary needs one, three, seven, fifteen and seventeen for
the same correct verdicts. Both binaries remain UNKNOWN when restricted to
the first incremental bound. Explicit fixed-unwind controls also remain
UNKNOWN with the live cut retained.

The C++ unit keeps earlier and late failures, defined callees, finite nesting,
a live cut inside a callee, resume, hard local bounds, all-checks mode and
candidate-collecting base walks. It sets the folding allowance to zero and
supplies the ordinary doubled bound progression. Counts of sixty-five and
sixteen hundred demonstrate that finite tails have no old size or shared
iteration cap; the latter traverses more extra callee instructions than the
removed instruction allowance. A symbolic trip count constrained by an
assumption keeps its ordinary cut until a sufficient ordinary bound. Tests
whose sole purpose was exhausting or refilling removed allowances are dropped.

Both preprocessing programs and their RUN lines are restored to the original
nonvolatile versions. The first bound cuts, while a later bound resumes the
prefix and completes the finite loops. Their comments now describe that
behavior without the old fixed-bound or timing claims. The witness-input
regressions remain unchanged: their induction coverage and ignored-witness
control still apply.

The targeted run reports `100% tests passed, 0 tests failed out of 15`, covering
the unit, both twins and widths, both preprocessing modes, both witness-input
widths, both solver-prefix regressions and both tail-forward widths.

## Named combinations sample

The full sample is the 25 ILP32 inputs pals_lcr.N.1.ufo.BOUNDED-2N.pals plus
Problem12_labelLL, with N from four through eight and LL in 01, 02, 04, 05 and
09, as specified in the earlier combinations survey. All 25 changed runs give
FALSE_REACH at assert.assertion.1 with final traced i2 equal to 2N minus one.
N equal to four or five finishes at bound three; six through eight finish at
bound seven. Each retains two unchecked properties. No passing prefix is
mistaken for a safety proof.

All 25 answers agree with the main binary's explicit local-depth
controls: global unwind one, with main1's loop set to 2N plus one. Ordinary
main runs reached the external twelve-second limit without a verdict. The
changed sample used a sixty-second external limit and all runs completed.
These are test controls, not verifier policies; no timing conclusion follows.
The combined programs, dispatcher, property files and original path guards
remain intact. Benchmark witnesses were not independently replayed.

## Validation

Natively under ASan+UBSan at 64 bits, the twins and the restored
preprocessing programs reach the expected safe or error exits without
sanitizer findings. `ctest -L vereda` passes.

Follow-up issues: #1906.
