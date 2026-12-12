# Floating-point operations in slow inductive steps

The add/sub trial proves the same four of 21 tasks as current main. Both
builds time out on the other 17. File-60's step regresses from 20.408 s to
66.638 s. Filter1 improves from 2.264 s to 1.879 s and interpolation2 from
2.512 s to 2.312 s. The sample does not justify adopting this as a default
performance optimization.

The baseline is main at aeed9379d. On amount250 file-60 its step took
20.4 s and proved the property at bound one after an abstract SAT and an
exact retry; main at bd20445e2 took 21.0 s the same way.

Each run used the unreach-call property, -m32, incremental BMC, k-induction
and SMT dumping, with two verifier slots and a 120 s process limit.
Step solve seconds include exact retries. A process killed during a base
solve provides no measurement of that unfinished solve or of a subsequent
step. A process killed inside a step provides no final time for that step.

The SMT counts start at the persistent assertions and the final disjunction
of violations, following shared definitions once. This excludes the temporary
equations for exact retries. Counts are textual applications, so identical
inline terms may count several times. Literal bit patterns spelling FP
constants are excluded. The BV-to-FP and FP-to-BV columns count representation
bridges. A source arithmetic operation lowered entirely to bit vectors has no
corresponding native FP operator in the dump.

File-60 has 26 additions, 12 subtractions, six negations, 104 NaN predicates,
86 nonliteral bits-to-FP applications and 48 FP-to-bits applications. Its
ordered comparisons comprise 34 equalities, 50 greater-or-equal, 54
less-or-equal, 18 greater-than and 12 less-than applications. No native square
root, remainder, FMA or round-to-integral application survives in that query.

The December 8 add/sub experiment regressed file-60 from 16.293 s to 24.211 s
with selective exact refinement. It measured six hardness tasks. The broader
sample here includes floating-point filters and library code.

## Sample selection

The screen ran 37 distinct tasks. It required at least one second of completed step solves across
bounds, or a run killed while solving a step. This criterion only selects
benchmarks. File-60 and 20 float-benchs tasks qualified for the paired sample.
The digits regressions and the first three newlib cases completed in the base
case. Two other newlib cases reached the step in under a second and serve as
controls. Zonotope_2 was already running when the sample filled and also
timed out in its step. Of the 21 representative baseline queries, 18 contain addition or
subtraction (15 contain add, 17 contain subtract). Ordered comparisons occur
in all 21 and NaN tests in 20. The divmul pair and exp_loop contain neither. The Newton and
Householder programs perform their iterations with arithmetic rather than a
native sqrt in these queries.

## Trial encoding

The trial uses a distinct function for addition and subtraction, keyed by
operand and result sorts. The rounding mode is an argument. An exact adder
or subtractor is therefore an interpretation of its own function, including
when several calls share operands. Three implications constrain the result.

* A NaN operand gives a NaN result under IEEE addition and subtraction.
* For addition, two operands at least zero give a result at least zero.
  For subtraction the second operand must be at most zero. Both contributions
  then point toward positive infinity, so opposite infinities cannot cancel.
  Overflow can give positive infinity. Rounding can give either signed zero,
  both of which satisfy the weak comparison.
* Reversing both input and output comparisons gives the corresponding
  nonpositive result by the same reasoning. Ordered comparisons exclude NaNs
  from both sign guards. Neither guard constrains an invalid infinity sum.

These facts hold for every rounding mode. The exact interpretation satisfies
every abstract query constraint, so abstract UNSAT proves exact UNSAT. On
abstract SAT the driver pushes the defining equations of *all* recorded FP
operations and divisions, solves again, and pops the frame. An exact SAT
step refutes inductiveness. Only a reachable base case can report a program
counterexample.

An independent solver check searched for a violation of the three facts on
unconstrained operands for both operations, across all five IEEE rounding
modes. All 20 queries were UNSAT (native binary16 and a small BV-encoded
format with three exponent bits and three stored fraction bits).

The sign regression proves by abstract UNSAT at k=1 in 0.033 s on ILP32 and
0.034 s on LP64. The exact baseline took 0.048 s on both. Its false twin
fails in the first base case on both builds. A separate bounded-sum regression
gives abstract SAT and then exact SAT at k=1 and k=2, followed by a reachable
base violation. The sign and refinement tests also give the expected outcomes
with forced BV encoding. Native LP64 ASan/UBSan runs agree with the
verifier outcomes. ILP32 executables agree under qemu-i386.

## Paired timings

Seconds sum the verifier's completed step timers across bounds and loops.
A tilde marks an unfinished step, estimated from its dump timestamp to process
exit. TO step means the process was killed during a step. TO other means the
120 s limit expired elsewhere. The query column identifies the interrupted
step or the longest completed step on main. Different bounds can be reached
within the limit, so sums on timeout rows can cover different work. A dash
means no step solve.
Counts name each residual operation in that query. The full set of per-query
counts is in the local measurement artifacts.

| Task | Main step seconds / outcome | Trial step seconds / outcome | Main query | Main operations |
|---|---|---|---|---|
| hardness_operatoramount_amount250_file-60 | 20.408 / safe | 66.638 / safe | k1 | FP-to-bits 48, bits-to-FP 86, add 26, eq 34, geq 50, gt 18, isNaN 104, leq 54, lt 12, neg 6, sub 12 |
| bary_diverge | 42.212 + ~77.3 / TO step | 117.989 / TO other | k2 | FP-to-bits 11, bits-to-FP 33, add 6, geq 11, gt 3, isNaN 36, leq 11 |
| divmul_buf_diverge | 29.569 + ~89.3 / TO step | 18.104 + ~101.1 / TO step | k128 | geq 258, isNaN 1032, leq 258 |
| divmul_diverge | 76.715 + ~40.9 / TO step | 82.705 + ~34.7 / TO step | k256 | geq 514, isNaN 2056, leq 514 |
| exp_loop | 70.477 / safe | 49.231 / safe | k29-loop3 | geq 4, gt 1, isNaN 378, leq 3, neg 1 |
| feedback_diverge | 37.497 + ~81.1 / TO step | 20.564 + ~98.7 / TO step | k128 | geq 257, isNaN 1032, leq 257, sub 386 |
| filter1 | 2.264 / safe | 1.879 / safe | k1 | add 2, geq 4, isNaN 8, leq 4, sub 2 |
| filter2 | 52.791 / TO other | 17.311 + ~77.8 / TO step | k2 | add 6, geq 8, isNaN 60, leq 8, sub 6 |
| filter2_alt | 43.510 / TO other | 83.244 / TO other | k3 | FP-to-bits 9, bits-to-FP 25, add 8, geq 9, isNaN 80, leq 9, sub 8 |
| filter2_iterated | ~119.9 / TO step | ~119.8 / TO step | k1 | FP-to-bits 26, bits-to-FP 74, add 22, geq 6, isNaN 248, leq 6, sub 8 |
| filter2_reinit | 71.828 / TO other | 38.136 + ~50.2 / TO step | k2 | add 6, geq 8, isNaN 60, leq 8, sub 6 |
| filter2_set | ~116.7 / TO step | ~115.2 / TO step | k1 | add 6, geq 11, isNaN 40, leq 11, sub 2 |
| filter_iir | ~119.5 / TO step | ~119.5 / TO step | k1 | FP-to-bits 8, bits-to-FP 32, add 8, geq 4, isNaN 88, leq 4, sub 8 |
| interpolation2 | 2.512 / safe | 2.312 / safe | k1 | bits-to-FP 14, add 2, geq 3, isNaN 16, leq 5, sub 4 |
| inv_Newton-1 | 55.805 / TO other | 60.646 / TO other | k3 | FP-to-bits 1, bits-to-FP 1, geq 2, gt 3, isNaN 48, leq 2, lt 3, sub 6 |
| inv_Newton-2 | 58.095 + ~49.1 / TO step | 41.837 + ~70.9 / TO step | k4 | FP-to-bits 1, bits-to-FP 1, geq 2, gt 4, isNaN 60, leq 2, lt 4, sub 8 |
| rlim_exit | 79.097 + ~37.4 / TO step | 42.532 + ~75.5 / TO step | k256 | add 256, geq 1025, leq 1025, neg 256, sub 512 |
| sqrt_Householder_interval | 1.926 / TO other | 2.277 / TO other | k1 | add 7, geq 2, gt 1, isNaN 96, leq 3, lt 1, neg 1, sub 2 |
| sqrt_Householder_pseudoconstant | 36.141 + ~9.0 / TO step | 21.433 + ~65.2 / TO step | k2 | add 29, geq 6, gt 6, isNaN 276, leq 12, lt 6, neg 6, sub 6 |
| sqrt_Newton_pseudoconstant | 22.490 / TO other | 21.225 / TO other | k1-inner1 | add 14, geq 6, isNaN 120, leq 11, sub 6 |
| sqrt_biNewton_pseudoconstant | 41.865 / TO other | 47.469 / TO other | k1-inner1 | add 20, geq 6, isNaN 192, leq 11, sub 6 |

### Controls from the other two benchmark families

| Task | Main step seconds / outcome | Trial step seconds / outcome | Main query | Main operations |
|---|---|---|---|---|
| float_req_bl_0880 | 0.248 / safe | 0.056 / safe | k1-loop1 | FP-to-bits 2, bits-to-FP 7, abs 5, add 2, eq 3, gt 2, isNaN 9, neg 2, sub 1 |
| float_req_bl_0881 | 0.243 / safe | 0.055 / safe | k1-loop1 | FP-to-bits 2, bits-to-FP 7, abs 5, add 2, eq 3, gt 2, isNaN 9, neg 2, sub 1 |
| digits_for | — / safe | — / safe | — | — |
| digits_bad_for | — / false | — / false | — | — |

On file-60 the trial still requires exact refinement. Its abstract query
removes all 38 adds and subtracts, but contains 256 NaN predicates and 131/135
greater-or-equal/less-or-equal comparisons, up from 104 and 50/54. Step
solve time increases from 20.408 s to 66.638 s. Both runs prove the property
at bound one. Peak memory at step completion rises from 451 to 821 MB.
The full step dump grows from 188,256 to 250,224 bytes.
With SMT dumping disabled, file-60's step took 19.160 s on main and 70.543 s
with the trial. Both proved at k=1 after an exact retry.

The divmul pair and exp_loop have byte-identical common step dumps in both
runs. For example, exp_loop completes with 99 identical dumps yet its step
sum varies from 70.477 s to 49.231 s. These single-run timings share a host
and do not support attributing that difference to the change. The two
newlib controls both improve from about 0.25 s to about 0.06 s.

The vereda CTest partitions each reported zero failures out of 2,574 entries.
Across both, 5,137 passed and 11 were skipped.

Follow-up issues: #1169 stays open for file-60's exact-refinement cost and the BV-encoded operations in slow steps.
