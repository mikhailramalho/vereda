# Successive differences in array prefixes

The survey in #2505 isolated fourteen reachability tasks where each
iteration reads the cell just written. The earlier frame proof correctly
declined to walk the body on unchanged memory. The new fallback proves a
closed form for each array in sequence.

## Frame and recurrence

Iteration zero runs on entry memory. For positive k, a private walk stores
a fresh integer x into the preceding cell. Every read of this object must
access that entire cell. Every store must write the entire current cell,
and at least one store must execute on every path. The walk must reach
the back edge on the whole domain. This also checks accesses used to
compute addresses and guards. The span proof prevents different
iterations from aliasing. The real representative iteration executes
with the proved preceding value and keeps the ordinary checks.

Two concrete iterations with a zero predecessor propose differences.
Taking the written side of a conditional read only proposes a value.
For an even constant second difference 2h the solver must prove

    next(k, x) = x + d + (k - 1)*2h

for every positive k in the loop and all x. Here d is the proposed
difference at k = 1. Then the value at iteration k is exactly

    value(0) + (d - h)*k + h*k*k

modulo the element width. A seed immediately preceding the first write
can be included in the data lambda after checking the first step against
that seed. Its original provenance remains unchanged. Unsupported loops
keep the existing fallback.

For the downstream equality check the polynomial proof treats a constant
left shift as a power-of-two product. If two sums each have one product
part, a constant difference of these parts reduces the comparison to
an equality on the two other terms. The solver still proves all side
conditions and this residual equality.

## Measurements

The 95-row array-invariants set used the wrapper with k-induction,
incremental BMC, unlimited k steps, per-task width and property and
a 60 second limit. Summed wall times include timeouts. Runs shared CPU
capacity with regression jobs, so times include contention.

| Build | Correct | Wrong | Timeout | Seconds |
|---|---:|---:|---:|---:|
| ee9b7d23c | 28 | 0 | 67 | 4056.94 |
| Polynomial comparisons (#2516) | 36 | 0 | 59 | 3564.54 |
| Polynomial comparisons and carried arrays | 50 | 0 | 45 | 2775.23 |

All 36 previous proofs remain. The 14 additional proofs are eqn1 through
eqn5, ifeqn1 through ifeqn5, sqm, sqm-if, nsqm and nsqm-if. Together these
took 29.50 seconds. They involve two array writers in succession and a
third loop checking the quadratic identity.

The safe case, its false twin, unsigned wrap, a conditional alias, a
missing write and an older-cell dependence passed at both pointer widths
in 6.75 seconds.
The focused regression set had 360 passes, 10 skips and no failures
in 87.38 seconds. The existing kinduction_prefix_sum test now succeeds
at both widths and moved from FUTURE to CORE.

Follow-up issues: none
