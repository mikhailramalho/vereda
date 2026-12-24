# Polynomial discovery and step validation

## Scope

For #2651, the two ReachSafety-Loops result XMLs from run 51510907550
contain 306 expected-true unreach-call rows in nla-digbench and
nla-digbench-scaling. Of those, 204 were correct and 102 unresolved.
These are raw counts. The 49 in the issue came from a smaller comparison
set. On main 5a5530ca6, which includes #2621, rerunning the 102 recovered
33 geometric-series cases and ps2-ll and ps6-ll. Of the remaining 67
timeouts, 14 never reached the inductive step within the measurement
limit.

## Offline experiment

For each polynomial update T, expand every nonconstant monomial m of
degree at most d into m(T) - m. Stack the coefficient matrices for all
branches with one extra column for the common constant increment.
An integer vector in the nullspace gives q(T) = q + c. I used SymPy's
rational nullspace and cleared denominators before interpreting a row
at machine width. A fixed invariant needs c = 0 or an iteration counter
to absorb the increment.

I tested representatives from bresenham-ll, egcd-ll, fermat2-ll, lcm2,
sqrt1-ll, cohencu-ll_fixed, knuth and ps2/3/4/6-ll. The degree was two
for the first five, three for Cohen and Knuth and the exponent in the
power-sum family. For example, both LCM updates preserve x*u + y*v.
The EGCD updates preserve b*p - a*q and a*s - b*r. For PS3, increment
y and add the new square to x. The resulting conserved polynomial is
2*y^3 + 3*y^2 + y - 6*x. Many of these identities already occur as
assertions. I excluded the nested and division-based transitions from
this injection experiment.

At k = 1 with a six-second local measurement limit, main proved PS2
and PS6. Injecting the equalities at the header as assumptions also
made LCM2 pass. This assumes the assertion itself and gives no proof.
Requiring the injected equations as assertions yielded no new proofs.
A diagnostic build disabling the step product abstraction of #1363
timed out on all eleven original inputs, including PS2 and PS6.
Neither result justifies adding a general proposal pass at this point.

## Changes

Instead, extend the modular equality checker of #2621. For a choice
encoded as q + c*(p-q), c is a Boolean indicator. Products of choices
using the same c can replace positive powers of c by c. Track only
actual selectors, so ordinary bit-vector squares retain multiplicity.
This lets the two LCM2 updates jointly preserve the dot product. In
PS3, LLVM spells a negated expression using a complement. Interpret
~x as -1 - x at the original width in guarded polynomial collection.
Neither rule changes ordinary bit-vector evaluation or divides a
modular equality by a factor.

## Validation

Used Release builds with LLVM 23.1.6, Bitwuzla 0.11.1 and sv-benchmarks
eb5dbd4c217. In separate directories per input, run

```sh
timeout -k 2 15 "$SRC/vereda-wrapper.py" --bin "$BIN" --clang "$CLANG" \
  --incremental-bmc --k-induction -m32 \
  --property-file "$SV/c/properties/unreach-call.prp" "$INPUT"
```

In a separate matched sweep of the 30 LCM2 and PS3 inputs (the unscaled
file and all 14 scaling files per family), main solved 15 and the change
solved 29, all at bound one. Of the 29, 27 used induction and two
completed unwinding. The slowest completed run took 1.64 seconds.
lcm2_unwindbound1 timed out in the base case on both. All 15 expected
false geometric-series inputs returned false. These are local measurements
on a shared machine. The time limit is solely for benchmarking.

Across the original 102 unresolved rows, 46 completed versus 35 on main,
with no lost verdicts. Nine LCM2 and two PS3 cases account for the gain.
The remaining 56 exceeded the local limit. The original 204 correct
rows were outside this rerun except where they overlap the separate
family sweeps.

Follow-up issues: #2651 (candidate generation), #1363 (step products).
