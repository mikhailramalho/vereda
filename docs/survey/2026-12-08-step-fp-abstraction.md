The inductive step now abstracts FP division, multiplication and numeric
conversions with uninterpreted functions. The base case keeps its encoding.
Functions distinguish the operation, argument sorts and result sort.
Rounding modes are arguments. NaN inputs imply NaN results for FP arithmetic
and FP format conversions. Integer-to-FP results cannot be NaN.
These facts admit every exact interpretation, including signed zeros,
infinities and rounded results. No real-number identities are assumed.

An abstract UNSAT answer proves the step. On SAT the driver adds all exact
FP and integer division equations in a temporary scope and solves again.
It pops those equations before another bound. Step dumps include them.
The exact equations use the abstract operands, whose own equations restore
their definitions. A SAT step is never a program counterexample.

The baseline is 101b64e1, with integer division abstraction from #1110.
Both binaries were built in this worktree with LLVM 23.1.6 and Bitwuzla 0.11.1.
Six hardness .i tasks ran with -m32, --property unreach-call,
--k-induction --max-k-step 3. Each used gnutimeout -s KILL 300 on CPUs 70-79.
There were at most four verifier processes. No build or test ran beside them.
Each reported SUCCESSFUL at k = 1. These are one-run verifier step solve
seconds before/after, including any exact retry, rather than dump replays.

Fillercode filler_ps_ci file-152: 2.875/2.758.
Operatoramount amount250 file-60: 55.341/15.207.
Floats has_floats file-152: 0.023/0.024.
Fillercode normal file-152: 2.527/1.376.
Operatoramount amount50 file-152: 2.425/1.368.
Operatoramount amount25 file-152: 0.005/0.005.
File-60's abstract step was SAT; the exact retry proved UNSAT.
File-152, normal and amount50 proved with abstract FP operations.
The other two steps had only integer division abstractions.
File-60's total verifier time was 64.640/24.714 seconds.
The solver schedule changes, so an exact retry can beat the original solve.
No claim about standalone exact-formula replay follows from these numbers.
Raw logs are in scratch/before and scratch/initial; scratch/measurements.csv
records the six pairs. An initial amount10 candidate had no step checks and
was replaced by amount50. Its unused log is retained.

Five C regressions cover abstract proofs, exact refinement, base violations
and distinct multiplication/division functions. All five had 33 native runs
with address and undefined-behavior sanitizers, including guarded NaNs and
infinities. There were no sanitizer errors. Leak detection was disabled
because the sandbox prevents LeakSanitizer process inspection.
The vereda label passed 3,467 tests and skipped five in 376.11 seconds.
The k-induction selection passed 189/194 and skipped 27/27 before/after.
Its CTest wall time was 16.35/15.90 seconds; the latter includes five new tests.
For 210 common recorded runs, summed wall time was 41.859/38.509 seconds
and summed solve time was 3.190/2.334 seconds. These are single-run samples.
CTest used -j16 with four slots per test and foreground timeout wrappers.
Logs and per-test JSON statistics are under scratch/.

FP add, subtract, remainder, library operations and FP/bit bridges stay exact.
Conversions between native and BV FP encodings also stay exact.
There are no verifier limits, budgets or thresholds in this change.
No extra operations were needed for the measured improvement.

Follow-up issues: #1169 (addition, subtraction, intrinsics and BV-encoded
conversions stay exact).
