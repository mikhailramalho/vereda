# Polynomial inner values at varying counts

Part of #2051, following the recurrence composition in #1903.

## Composition

Completing an inner SCEV AddRec through `getSCEVAtScope` introduces
unsigned division in a symbolic outer index. The existing recurrence
solver then cannot recognise the outer step. Follow single-input LCSSA
phis before completing them, and compose the inner polynomial first.

For an inner polynomial P of degree d and an affine outer count C,
evaluate P(C(0)), ..., P(C(d)). Successive finite differences give the
Newton coefficients of P composed with C. These are outer-loop invariants,
so SCEV can construct an outer AddRec without division in the outer index.
The inner starting value is kept outside this construction: it can be the
unknown outer accumulator that the existing solver subtracts afterwards.
Nonconstant inner difference coefficients must be outer-loop invariant.

Composition requires SCEV to zero-extend the count into an affine AddRec
of the same outer loop. If the cast remains outside the recurrence, refuse
the composition. This uses SCEV's proof of no unsigned count wrap, including
for a descending count with a symbolic starting value; it adds no assumption.

Samples use max(count width, value width) + d + 1 bits. An integer-valued
binomial polynomial of degree d modulo 2^w has a period dividing 2^(w+d).
The extra bits therefore preserve the powers of two divided out of d!,
even when interpolation samples cross zero outside the actual loop domain.
Each sample is truncated to the value width before differences are taken.
The resulting recurrence uses ordinary modular arithmetic. In particular,
truncating a count to the accumulator width before sampling would be wrong.

## Regression coverage

All eight triangle, stride, narrow and descending tests now meet their
expectations at both pointer widths with unwind two and are CORE. Main
fails all sixteen runs on unwinding. The added quartic safe/false pair
uses an inner degree-three value and also passes at both widths with
unwind two; main fails all four runs on unwinding. The existing wrapped
count twins retain their verdicts. Native Clang ASan+UBSan executions
agree with every promoted or new test's expected source verdict (descending
uses n=12, the false twin's counterexample).

The final full build succeeds. The complete summary group plus the five
native/witness sanitizer harnesses passes: 244 checks, zero failures, eight
existing FUTURE search checks skipped. Two full-suite halves hit their
295-second deadlines after 1,847 and 1,724 completed checks, so CI gives
the complete suite result.

## Measurements

The eight issue tasks ran with a 60-second limit, 8 GiB address-space
limit, LP64, and the incremental BMC and k-induction options from
`contrib/benchexec/vereda.xml`. Assertion checking stays enabled: selecting
unreach-call would turn these fixtures' assertions into assumptions.
Main answers six correctly and times out on both triangle tasks. This
change answers all eight correctly; triangle false/safe finish in
0.38/0.34 seconds including compilation. These local timings are guides.

For the callee trial, the caller writes 12 cells and a noinline updater
contains one through four nested 12-trip loops. Its own-cell version is
summarised once; a neighbour-read version refuses the summary. Both assert
their exact final value. These additional eight cases use unwind 13 instead
of incremental BMC (the options are incompatible), also with 60 seconds and
8 GiB. Every verdict is successful on both binaries. End-to-end seconds:

| Depth | Main own-cell | Change own-cell | Main neighbour | Change neighbour |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 1.04 | 1.14 | 1.14 | 1.17 |
| 2 | 0.81 | 1.21 | 0.89 | 1.04 |
| 3 | 1.34 | 1.29 | 2.01 | 2.20 |
| 4 | 3.89 | 4.68 | 13.68 | 15.32 |

These single runs shared the host with regression testing; differences are not
reliable speed comparisons. They confirm the multiplicative cost of deep
callee trial walks and retain the same admission decisions. No nest budget
or time-based switch is introduced.

## Scope

This implements polynomial composition for affine counts, including symbolic
and descending counts when SCEV proves no wrap. Unsupported counts keep the
existing path. It does not change the memory frame proof or summary replay.
Replaying heterogeneous memory and lifetime effects requires a separate
transition representation and remains substantial work under #2051.

Follow-up issues: none (heterogeneous memory and lifetime replay stays in #2051)
