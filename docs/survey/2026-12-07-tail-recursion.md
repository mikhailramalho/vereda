# Complete tail recursion as loops

Main f503a896 still bounded tail recursion call by call. Before loop shaping, the loader now probes LLVM 23 tailcallelim on a clone of each directly self-recursive function. It transforms the original only if every direct self-call disappears. Reapplying a successful probe preserves surviving instructions, debug records and loader weak handles. Failed probes leave original bodies untouched. Newly added tail hints are removed from accepted functions to preserve the existing termination prover.

The earlier partial-elimination approach was dropped: it mixed loops with remaining recursion in Fibonacci05. The revised prepared function body is identical to main's. In the full rerun, both versions report FALSE_REACH at 0.340 CPU seconds in both samples, with peak RSS 54,844/55,052 KiB (main/head). Four redundant disable_tail_calls edits were removed; twelve preserve real recursion coverage. New safe/false and IR regressions check that complete elimination succeeds while rejected partial elimination retains both calls and their original annotations. The new C examples also pass their intended ASan/UBSan checks; the i386 sanitizer runtime is unavailable.

The rerun covers 270 SV-COMP task/property pairs from 108 YAML inputs and 33 imported runs, twice per version in main/head/head/main order. All pairs are stable; there are no conclusive verdict flips or disagreements with supplied SV-COMP expectations. Gains are inconclusive-to-conclusive changes; verdict changes include gains and losses.

| Set | Main/head conclusive | Gains | Losses | Verdict changes |
| --- | ---: | ---: | ---: | ---: |
| SV-COMP | 192 / 202 | 10 | 0 | 10 |
| Imported | 14 / 18 | 4 | 0 | 4 |
| Total | 206 / 220 | 14 | 0 | 14 |

The eight termination gains in recursive-simple are id_o10 (10.040 to 0.175); id_o100 (10.040 to 0.180); id_o1000 (10.035 to 0.180); id_o20 (10.045 to 0.185); id_o200 (10.040 to 0.185); id_o3 (10.035 to 0.180); sum_non_eq-2 (10.035 to 0.185); sum_non_eq-3 (10.040 to 0.185). Values are mean CPU seconds, main to head; every main sample timed out. The two reachability gains are id_o1000 (10.040 to 0.180, FALSE_REACH); sum_non_eq-2 (10.040 to 0.185, TRUE).

The imported gains are cwe_recursion_noreturn_base (0.350 to 0.265 CPU seconds); cwe_recursion_unwinding_unmapped (0.345 to 0.260 CPU seconds); cwe_uncontrolled_recursion (0.330 to 0.260 CPU seconds); cwe_uncontrolled_recursion_incremental (0.340 to 0.255 CPU seconds). All change UNKNOWN to SUCCESSFUL in ordinary verification; these are not termination claims. There are no lost tasks.

Total consumed CPU across both samples is 1,664.03 seconds on main and 1,462.58 seconds on head; maximum single-process RSS is 1,792,612/1,071,520 KiB. Timings include frontend and wrapper CPU and are rough on this shared machine. Runs used CPUs 70–79, at most two verifiers, a 6 GiB address-space limit and a ten-second timeout; imported runs also retain a nine-second runner timeout. Timed-out groups are killed and adopted children reaped for CPU/RSS accounting. Timeout samples are censored. Raw rows and per-task summaries remain only in scratch/.

The focused tests and imported subset pass. The full own-suite rerun passed 2,483 entries with zero failures and one expected skip in 504.24 seconds.

General recursion and additional nonlinear accumulator summaries remain follow-ups to #711. No function with a surviving direct self-call is transformed. All changes are uncommitted.
