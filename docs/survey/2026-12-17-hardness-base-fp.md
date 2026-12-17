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
a loop open. All other SAT answers and unknown answers require an exact
retry. Only the exact query can publish a counterexample.

The base records the exact equations as persistent definitions before
extending the prefix or solving candidates. This also preserves those
definitions across rollback and solver renewal. Each standalone dump
includes the exact equations. Step equations keep their temporary scope.

## Measurements

Release, LLVM 23, Bitwuzla 0.11.1, sv-benchmarks eb5dbd4c217, .i files,
CPUs 0–9. Each invocation used -m32 --property unreach-call --k-induction
--max-k-step 3 --dump-smt-too and a 60 second process limit.

I ran the two baseline and two patched tasks simultaneously while the
induction tests were running. This was a loaded machine. Times in seconds
describe these runs and are sensitive to contention.

| File | Baseline base | Baseline result | Patched base | Patched step | Patched total |
| --- | ---: | --- | ---: | ---: | ---: |
| 125 | 58.561 | step timeout | 11.465 | 45.883 | 58.510 |
| 97 | timeout | base timeout | 18.685 | 28.793 | 48.427 |

Both patched runs proved safety by induction at bound one. In an earlier
run with the build sharing the machine, the patched first-bound algorithm
finished in 29.1 and 20.1 seconds. With the same NaN rules only in the
step, both tasks also finished in a separate run, in 32.0 and 37.3 seconds,
of which the exact base solves took 18.0 and 28.5 seconds. Even on the
baseline, both tasks sometimes reached the step before timing out.

The original ten-case list was unavailable, as recorded in the December 8
remeasurement. I also ran the eight named amount500 inputs from the
December 12 joined-reads survey. With four concurrent verifiers and a
build sharing the CPUs, the abstract base discharged the safety checks
on files 5, 38, 56 and 98. Files 19, 77, 137 and 175 required exact retries.
All eight reached the step. Only file 98 finished within 60 seconds,
proving safety in 54 seconds. The other seven timed out in the step.
These diagnostic runs do not establish a speedup for that group.

Follow-up issues: #1095 tracks the remaining Hardness proofs.
