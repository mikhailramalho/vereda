# FP addition and subtraction in the inductive step

This records a change that was measured and not adopted. It builds on #1170 (FP
division, multiplication and conversions abstracted in the step). It saves
about 0.3 s on three small steps but costs 7.9 s on amount250 file-60, the
slowest one, and its selective refinement adds code for no net gain. Its code
is not in the tree.

The change abstracted LLVM FP addition and subtraction with separate UFs.
Argument and result sorts distinguish functions. Rounding is an argument.
Their NaN results are characterized exactly: a NaN input, or opposite
infinities for addition, or equal infinities for subtraction. Overflow
cannot produce NaN. No real-number arithmetic identities are asserted.

SAT refinement starts with model dependencies of the failed postcondition.
FP comparisons and bit bridges record operands alongside Terms' own nodes.
Boolean choices follow the model. Only mismatching exact equations are added.
If that slice adds nothing, all remaining model mismatches are refined.
Every equation holds independently of its selection. UNSAT therefore proves
the step with any subset. Each retry adds previously unrefined definitions.
There is no retry limit. A SAT step remains inconclusive, never a violation.
Exact equations are temporary; dumps still include all exact definitions.

The baseline is b33d7ca4, the head of #1170. Both use the prescribed fresh
build, LLVM 23.1.6 and Bitwuzla 0.11.1. All commands use CPUs 0-19.
The six survey tasks use -m32, unreach-call, k-induction and max-k-step 3.
Measurements run serially with gnutimeout -s KILL 300 and no build or test.
All six prove SUCCESSFUL at k = 1 before and after. These are one-run samples.

Reachable step text occurrences, excluding exact refinement equations:
filler_ps_ci file-152 has 4 adds, 8 subtracts, 4 negations and 30/24 bridges.
amount250 file-60 has 26 adds, 12 subtracts, 6 negations and 81/44 bridges.
has_floats file-152 has 0 adds, 0 subtracts and 2/2 bridges.
normal file-152 has 2 adds, 4 subtracts and 20/14 bridges.
amount50 file-152 has 2 adds, 4 subtracts and 20/14 bridges.
amount25 file-152 has 2 adds, 2 subtracts and 8/8 bridges.
Bridges list nonliteral BV-to-FP/FP-to-BV text counts. File-60 has one exact
numeric FP conversion. Sqrt, remainder, FMA and integral rounding are absent.
All per-kind predicate counts are in scratch/ablations/counts.json.

Hand ablations preserve existing UFs and add the IEEE NaN facts above.
Replay seconds without/add/sub/both: filler 3.310/2.897/2.655/2.601;
normal 1.673/1.479/1.261/1.042; amount50 1.640/1.453/1.202/1.030.
These stay UNSAT. File-60 stays SAT: 1.887/1.773/2.100/1.835 seconds.
Its bridge, negation and numeric-conversion ablations take 16.391, 5.081
and 2.929 seconds and stay SAT. These kinds remain exact, as do intrinsics.
Sharing its residual conversion UF and stronger old NaN facts also stay SAT.

Verifier step seconds before/after, including refinement:
filler_ps_ci file-152: 2.847/2.333. amount250 file-60: 16.293/24.211.
has_floats file-152: 0.025/0.024. normal file-152: 1.367/1.051.
amount50 file-152: 1.386/1.056. amount25 file-152: 0.005/0.006.
File-60 regresses by 7.918 seconds. Front-end wall time is 26.675/34.103.
Its retained refinement adds batches of 8, 12 and 2 equations.
Full, model-mismatch, execution-guard and whole-violation refinement trials
take 63.810, 45.575, 55.339 and 59.834 step seconds. Fresh solvers also regress.
No claim of a file-60 speedup follows. Logs and scripts are under scratch/.

The vereda label has 3,482 passes and five skips; its sweep takes 400.09 seconds.
Twelve wrapper failures pass on retry after Rust lookup and process group fixes.
K-induction has 194/209 passes and 27/27 skips in 16.22/17.09 seconds.
For 215 common records, wall sums are 39.920/39.828, solve sums 2.589/2.467.
Verdicts are unchanged. Fifteen new C tests have 1,500 ASan/UBSan runs with no errors.
The native harness and logs are under scratch/; leak detection was disabled.

Follow-up issues: #1169 stays open for file-60, whose step needs exact refinement
whatever is abstracted; intrinsics and BV-format conversions were not measured.
