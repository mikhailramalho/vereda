# Keep symbolic base growth close to the induction depth

During sequential k-induction a single step can discover several nested
cuts, try header candidates, then try comparisons and relations. Each
retry used to double the reachable base, even while the step was
refining the same depth. In kinduction_nested_relational_safe that
checked base bounds 2, 4, 8, 16 and 31 before finishing a proof at k=1.

Continue advancing the reachable prefix cooperatively. When a prefix has
nonconstant program checks and neither a finite cut certificate nor a
saved header test folded to the loop body, let a retry request one
configured increment while the base
has yet to pull ahead of this depth. If it has already advanced, carry
on with the unfinished step. Finite and folded prefixes still
double, as do prefixes with only unwinding or candidate checks.
The history rule uses the same distinction as before and still requires
a resumable walk. An available next doubling bound guarantees that one
increment fits on the configured grid, including the last bound.

Declining a speculative advance leaves every initiation, preservation,
program claim and unwind check intact. The outer driver still requires
a base covering the depth it proves. The next ordinary bound can advance
the base even if the step did not request it. A counterexample can take
more rounds to reach. Parallel workers and other yield reasons keep
their existing scheduling.

## Measurements

Release build against 99704ec3d, LLVM 23.1.6, camada 0.27, Bitwuzla,
CPUs 20–29 on a shared host. One pair per row with the revised binary
first except the 64-bit bounded early failure, which ran main first.
User CPU seconds and peak RSS MiB from GNU time include the
front end. The Vereda cases use the sequential RUN for each ABI.

An initial experiment restricted every symbolic prefix in this way.
That preserved the verdict but took 178 seconds per ABI on
kinduction_nested_bounded_early_false. Before iteration 100 its
program error is unreachable by construction, so only unwinding checks
need a deeper base. Keep doubling through such prefixes. The regression
now checks for the advance to 128 during the retry.

| Fixture and ABI | Main / revised CPU s | Main / revised MiB | Verdict |
| --- | ---: | ---: | --- |
| kinduction_callee_several_inner_safe-32 | 6.57 / 2.27 | 93 / 60 | SUCCESSFUL |
| kinduction_callee_several_inner_safe-64 | 6.34 / 2.22 | 98 / 58 | SUCCESSFUL |
| kinduction_nested_bounded_early_false-64 | 2.47 / 2.53 | 228 / 223 | FAILED |
| kinduction_nested_counter_safe-32 | 1.56 / 1.57 | 59 / 58 | SUCCESSFUL |
| kinduction_nested_counter_safe-64 | 1.57 / 1.56 | 57 / 58 | SUCCESSFUL |
| kinduction_nested_relational_safe-32 | 21.37 / 2.72 | 262 / 56 | SUCCESSFUL |
| kinduction_nested_relational_safe-64 | 21.43 / 2.83 | 260 / 54 | SUCCESSFUL |
| kinduction_retry_base_false-32 | 0.21 / 0.21 | 48 / 48 | FAILED |
| kinduction_retry_base_false-64 | 0.21 / 0.22 | 47 / 47 | FAILED |
| kinduction_retry_base_safe-32 | 0.17 / 0.16 | 47 / 47 | SUCCESSFUL |
| kinduction_retry_base_safe-64 | 0.17 / 0.16 | 45 / 46 | SUCCESSFUL |
| softsign_w16_r2_case_1_unsafe-32 | 0.75 / 0.75 | 54 / 54 | FAILED |
| softsign_w16_r3_case_1_unsafe-32 | 0.80 / 0.77 | 54 / 54 | FAILED |
| softsign_w32_r1_case_0_false-32 | 0.85 / 0.79 | 51 / 51 | FAILED |
| softsign_w32_r1_case_0_negative_false-32 | 2.05 / 2.08 | 94 / 97 | FAILED |
| softsign_w32_r1_case_0_negative_safe-32 | 2.20 / 2.15 | 96 / 95 | SUCCESSFUL |
| softsign_w32_r1_case_0_safe-32 | 3.87 / 3.72 | 96 / 104 | SUCCESSFUL |
| softsign_w32_r1_case_0_unsafe-32 | 1.03 / 1.26 | 54 / 54 | FAILED |
| tanh_w32_r1_case_0_unsafe-32 | 1.04 / 1.12 | 54 / 54 | FAILED |

The three nested safe programs prove at induction depth one. The new
expectations in nested_relational_safe check the first cooperative
advance, subsequent relation retry and proof depth, and rule out
further speculative advances at that same depth.

The retry_base_false example keeps the 2, 4, 8, 9 sequence and
reports the reachable failure. The safe twin passes. The three local
softsign controls that enter the retry schedule keep 3, 7, 15, 31, 63.
The four SV-Benchmarks neural-networks unsafe inputs use the unreach-call
property on ILP32 with incremental BMC and k-induction. These already
find reachable failures before that schedule starts on both versions.
They control verdicts and cannot measure the retry policy itself.

The focused CTest run covered 193 Vereda and 46 imported k-induction
cases. It had 231 passes and eight existing FUTURE or KNOWNBUG skips.

Follow-up issues: none
