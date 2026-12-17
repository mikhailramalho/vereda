# Floating-point safety checks in the first induction base (#1111)

The two named operatoramount500 cases can spend most of their first
bound in the solver even though their walk takes hundredths of a second.
On 1ae21e21d, the bound-one dumps for files 125 and 97 contain three
and five floating-point divisions respectively, two multiplications each,
and repeated ordered equalities. The base dump disjoins the safety and
unwinding checks. A SAT answer for that disjunction can just be an open
loop and does not reproduce the driver's safety query.

## Isolating the cost

With a fixed unwind of one and unwinding assertions off, the properties
alone proved in 8.3 and 13.5 seconds respectively. This also changes
solver scheduling, so the difference from the incremental solve cannot
be attributed solely to unwinding. Extending the nested read dry run to
distinct array arms left the 40 and one select occurrences unchanged.
Abstracting just integer and FP divisions proved both properties. Enabling
the step's broader arithmetic abstraction instead gave SAT on both safe
properties. Retaining exact NaN classification made both abstract safety
queries UNSAT. In particular, even a comparison of a value with itself
can fail for a NaN.

The floating-point functions still depend on the operands and rounding
mode. A format conversion preserves the NaN predicate, and an integer
converted to floating point never produces NaN. For two non-NaN inputs,
division produces NaN exactly for two zeros or two infinities, and
multiplication for a zero and an infinity in either order. These
conditions include both signs of zero and infinity. They impose no
real-number identities on rounded results.

## Proof and retry

A fresh single-property unreach-call induction base now tries the FP
abstraction before the ordinary solve. The exact functions satisfy the
abstract equations. UNSAT therefore discharges the corresponding checks.
The solver checks program failures and unsupported executions before
bound cuts. An abstractly reachable bound cut can conservatively keep
a loop open. A potential violation outside an unwinding check triggers
one refinement if there are pending NaN equations. Both base and step
retry the abstract query with
the exact NaN conditions. A remaining potential failure needs exact
arithmetic. Unknown base answers also fall back to exact arithmetic.
Only the exact query can publish a counterexample.

The base records the exact equations as persistent definitions before
extending the prefix or solving candidates. This also preserves those
definitions across rollback and solver renewal. Each standalone dump
includes the exact equations. Step equations keep their temporary scope.

## Softsign regression

In the first safe softsign base, the only check asks whether a loop is
still open. Applying the abstraction to 15 products by zero and 15 by
one introduced 30 unknown function applications and 90 occurrences of
the NaN predicate. The exact product already has simple operands.
Keeping multiplication by either sign of zero or one exact avoids the
unknown applications. It also preserves negative zero and the invalid
product of zero and infinity. The first base and step dumps with
--dump-smt-only --max-k-step 1 are byte-identical to main.

For the remaining abstract operations, the initial query uses the existing
one-way NaN propagation. The additional classification equations stay out
of the solver until a possible violation calls for refinement. An open
bound alone never triggers that extra solve.

## Measurements

The baseline is b14991e8f. The two amount500 inputs from sv-benchmarks
eb5dbd4c217 used -m32 --property unreach-call --k-induction --max-k-step 3
--dump-smt-too with a 60 second limit.

Both main runs timed out during the step. Both revised runs proved safety
by induction at bound one. Times below are seconds.

| File | Main base | Revised base | Revised step | Revised total |
| --- | ---: | ---: | ---: | ---: |
| 125 | 17.990 | 4.391 | 17.220 | 21.946 |
| 97 | 27.433 | 5.873 | 9.763 | 15.907 |

The original list of ten timeouts was unavailable, as recorded in the
December 8 remeasurement. An earlier trial with eager classification on
1ae21e21d also covered the eight amount500 cases in the December 12
joined-reads survey. All eight reached the step. Only file 98 completed
in 60 seconds. These runs predate the lazy refinement change.

Paired regression runs used the same source and RUN flags for both binaries.
The first safe configuration uses sequential induction. The second safe
configuration and the false case use parallel induction.

| Softsign case | Main wall s | Revised wall s | Main peak MB | Revised peak MB |
| --- | ---: | ---: | ---: | ---: |
| safe | 26.68 | 26.54 | 1045 | 1044 |
| safe@run2 | 37.69 | 37.16 | 1905 | 1906 |
| false@run2 | 65.43 | 64.15 | 2726 | 2756 |

Follow-up issues: none
