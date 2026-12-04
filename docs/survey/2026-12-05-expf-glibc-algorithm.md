# expf through glibc's algorithm (#591)

Issue #591 reports that most neural-networks tasks time out in the libm
models of #588. This entry measures where the time goes today and replaces
the expf model, the one most of the timed-out tasks share, by the algorithm
glibc itself uses.

## Today's state

The pinned SV-Benchmarks commit (55691fce) has 110 neural-networks
unreach-call tasks whose own code calls a libm function Vereda models:
cos, elu, erf, exp, expm1, gaussian, gelu, glu, log, log1p, logistic, sin,
softmax, softplus and tanh. The issue's 126 also counted 16 poly_* tasks;
those reach no libm function (their layers are relu and linear, and only
fabsf, an intrinsic, is called), so their timeouts are not the models'.
Each task ran with `-m32 --property-file unreach-call.prp`, 60 s, at most
10 at a time on cores 50-59, with a binary built from main at 51ac7722.

Of the 110, 36 were answered correctly and 74 timed out; none was wrong.
Every timeout was in the solver at the first bound (3 or 7 for softmax,
whose loops need them): the walk took under 0.1 s in all of them. Tasks
with a single call time out as well (`exp_1_safe` checks `expf(x) >= x + 1`),
so the cost is in the model's formula, not only in comparing two calls.

By the function their timeouts go through, expf leads: softmax 13, logistic
6, exp 5, softplus 5 (with log1pf), gaussian 3 and glu 2 make 34 of the 74.
expm1f comes next with 14 (expm1 6, tanh 5, elu 3), then sinf and cosf (10),
erff and gelu (8), logf and log1pf (8).

## Cause

expf computed `exp_d`: a reduction by ln2 in two parts, then fdlibm's
expm1 kernel, a rational approximation with a division, and a scaling
multiplication. On `exp_1_safe` the formula has 15 double multiplications,
16 additions and one division. A double multiplication or division blasts
to a 53-bit multiplier or divider, so each call costs the solver far more
than the float operations of the task around it.

glibc's expf (sysdeps/ieee754/flt-32/e_expf.c, Arm's optimized routines,
which musl also uses) needs much less for float precision: k = round(x
32/ln2), r the rest, a 32-entry table of 2^(i/32) with the exponent moved
by k/32, and a cubic in r, all in double, rounded once. The model now
computes exactly that: on `exp_1_safe` the formula has 6 multiplications,
7 additions and no division. The table holds 2^(i/32) itself rather than
glibc's entries with i<<47 taken off, so that k's integer part is added
to the exponent bits only; the result is the same double.

## Soundness

The model gives one result per argument, so it is sound where that result
is the one the real libm returns. Run natively over all 2^32 floats against
glibc 2.42, the new model equals i386 glibc's expf on every float (the
tasks are ILP32) and x86-64 glibc's on all but two, 0x1.04845ep+5 and
-0x1.f8cbb2p+5, where it is one ulp below (that glibc picks a variant by CPU
features at run time). The old model differed from x86-64 glibc on 170,648
floats, each by one ulp. The special values follow Annex F (F.10.3.1) and
glibc: NaN gives NaN, x above 0x1.62e42ep6 overflows to +inf, x below
-0x1.9fe368p6 underflows to +0, -inf gives +0, and the range in between,
subnormal results included, goes through the formula. The final comparison
that keeps the result non-negative stays.

## Results

The same 110 tasks with the new model, same settings:

| | before | after |
| --- | ---: | ---: |
| correct | 36 | 46 |
| timeout | 74 | 64 |
| wrong | 0 | 0 |

Newly answered: softmax_0_safe, softmax_10_safe (TRUE) and softmax_3,
softmax_5, softmax_7, softmax_12, softmax_13, exp_5, gaussian_3 and log_5
unsafe (FALSE). exp_4_unsafe goes from 52.7 s to 8.5 s. softmax_13 and
softmax_3 finish at 51 and 47 s, near the cap. Every timeout is still in
the solver at the first bound.

The timings come from this shared machine with ten runs at once; they are
fine for comparing two binaries on the same cores but noisy: log_3_unsafe
and log1p_3_unsafe, whose formulas did not change (they call no expf), went
from 21 to 35 s and from 29 to 40 s between the two sweeps.

The regression test lib_expf_false, whose second solve looks for an x with
expf(x) == 1 together with expm1f's bound, went from 10 s to 27-53 s over
seven runs; each of its assertions alone still solves in under 7 s. The new
lib_expf_glibc_false, which asks for x giving glibc's largest finite,
smallest subnormal and 1 + 2^-23 results, each among three floats, takes
3 s against 27 s with the old model. lib_expf_glibc checks exact results,
one of them at 0x1.44fce4p+1, where the old model was one ulp below glibc
and fails it.

## Not adopted

The issue's other directions were not needed for this step. Float versions
computing in float would lose the one-ulp agreement with glibc that the
verdicts rely on. A first stage with only range and monotonicity facts
needs the driver to fall back to the precise model on a counterexample, a
new mechanism outside the models.

## Remaining

The other models still use the fdlibm kernels in double with divisions:
expm1f, tanhf, erff (through exp_d and expm1_core), logf and log1pf
(log_tail divides), sinf and cosf. glibc's logf is Arm's table-driven
routine without a division, the same kind of change as here; glibc 2.41
and later compute expm1f, log1pf, tanhf and erff with CORE-MATH's
correctly rounded code. The safe tasks that compare two calls (monotonicity,
derivative, inverse) mostly still time out with a cheaper model; they need
facts about the function, not only a cheaper formula.

Follow-up issues: #906, #907, #908, #909.
