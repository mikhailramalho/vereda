# Reuse the reachable base while refining an inner transition

In sequential k-induction, a reachable unwind in the arbitrary-state
step exposes a loop the current unrolling does not cover. Before
replacing that loop with a transition, allow the base to explore
further. It still uses the existing doubling sequence on the configured
grid. Only the reachable base can turn a failing execution into a
program counterexample.

Once the transition is in use, adding header bounds, comparisons,
relations or back-edge hypotheses changes only the step. None of these
changes increases the induction depth or exposes a new cut. Reuse the
checked prefix, just as when dropping a failed candidate. The next walk
still checks the proposed hypotheses and the proof still requires
candidate initiation and preservation. The ordinary base loop and other
cooperative advances are unchanged.

On kinduction_nested_relational_safe, two cuts give two advances,
to 2 and 4. Main also advanced to 8, 16 and 31 as it refined the
transitions. All versions close the step at depth one. The regression
requires progress on a new cut and no additional advance immediately
after a candidate refinement.

On kinduction_callee_several_inner_safe, distinct cuts still cause the
base to reach 8. This change deliberately leaves that work in place.
The comparison in #2401 stops at 4 there. This alternative introduces
no configured lead, claim-count rule or new bound.
A program that spends many retries on a single cut could take longer
to reach a deep failure. In the controls, nested_bounded_early_false
still reaches 128, retry_base_false reaches 9, and the three local
softsign cases which exercise the schedule keep 3, 7, 15, 31 and 63.

## Measurements

One run per binary per row on CPUs 20–29, Release, LLVM 23.1.6,
camada 0.27. Columns give main 99704ec3d / #2401 c389d4d / this change.
The binaries share the same static library and differ in the driver.
Times and memory from GNU time include the front end. Runs overlapped
on a shared host, so small differences are noise. The Vereda fixtures
use the sequential RUN for each ABI. The four SV-Benchmarks neural-networks
unsafe inputs use ILP32, incremental BMC, k-induction and unreach-call.
Those four find their failures before the first retry.

| Fixture and ABI | User CPU s | Peak RSS MiB | Verdict |
| --- | ---: | ---: | --- |
| kinduction_callee_several_inner_safe-32 | 6.18 / 2.13 / 5.53 | 99 / 61 / 99 | SUCCESSFUL |
| kinduction_callee_several_inner_safe-64 | 6.10 / 2.08 / 5.57 | 98 / 61 / 99 | SUCCESSFUL |
| kinduction_nested_bounded_early_false-32 | 2.33 / 2.23 / 2.21 | 239 / 239 / 240 | FAILED |
| kinduction_nested_bounded_early_false-64 | 2.28 / 2.25 / 2.36 | 238 / 239 / 239 | FAILED |
| kinduction_nested_counter_safe-32 | 1.51 / 1.55 / 1.48 | 59 / 58 / 59 | SUCCESSFUL |
| kinduction_nested_counter_safe-64 | 1.56 / 1.55 / 1.47 | 58 / 58 / 59 | SUCCESSFUL |
| kinduction_nested_relational_safe-32 | 17.71 / 2.43 / 2.32 | 276 / 63 / 62 | SUCCESSFUL |
| kinduction_nested_relational_safe-64 | 17.05 / 2.45 / 2.30 | 276 / 63 / 63 | SUCCESSFUL |
| kinduction_retry_base_false-32 | 0.21 / 0.18 / 0.22 | 47 / 48 / 49 | FAILED |
| kinduction_retry_base_false-64 | 0.20 / 0.19 / 0.23 | 48 / 47 / 50 | FAILED |
| kinduction_retry_base_safe-32 | 0.16 / 0.15 / 0.16 | 47 / 46 / 47 | SUCCESSFUL |
| kinduction_retry_base_safe-64 | 0.16 / 0.17 / 0.15 | 45 / 45 / 45 | SUCCESSFUL |
| softsign_w16_r2_case_1_unsafe-32 | 0.70 / 0.72 / 0.71 | 54 / 54 / 54 | FAILED |
| softsign_w16_r3_case_1_unsafe-32 | 0.78 / 0.81 / 0.78 | 54 / 54 / 54 | FAILED |
| softsign_w32_r1_case_0_false-32 | 0.80 / 0.76 / 0.78 | 51 / 51 / 51 | FAILED |
| softsign_w32_r1_case_0_negative_false-32 | 1.90 / 1.81 / 1.81 | 101 / 102 / 101 | FAILED |
| softsign_w32_r1_case_0_negative_safe-32 | 1.84 / 1.77 / 1.76 | 102 / 102 / 101 | SUCCESSFUL |
| softsign_w32_r1_case_0_safe-32 | 3.61 / 3.21 / 3.31 | 100 / 101 / 100 | SUCCESSFUL |
| softsign_w32_r1_case_0_unsafe-32 | 1.04 / 1.05 / 1.11 | 54 / 54 / 54 | FAILED |
| tanh_w32_r1_case_0_unsafe-32 | 1.03 / 1.04 / 1.03 | 54 / 54 / 54 | FAILED |

The focused suite covered 197 Vereda and 46 imported k-induction cases.
There were 233 passes and ten existing FUTURE or KNOWNBUG skips.

Follow-up issues: none
