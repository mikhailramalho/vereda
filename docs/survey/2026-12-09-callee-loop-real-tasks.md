# Repeated callee entries on ReachSafety tasks

This round measures the combined-header change for #1134. Production code did not change.
Main is merge-base 101b64e19b1bbe5e1600233f1a95fce7deadbc63. Both binaries were built fresh with LLVM 23.1.6.
The dataset is sv-benchmarks 7512b3bc770334ca27c143bcdcc85ca3d15b79da.
The 15 ReachSafety categories contain 14,843 unique unreach-call tasks: 11,524 true and 3,319 false.
The category list comes from the local SVCOMP27 ReachSafety table metadata; the manifest is scratch/round3/tasks.json.
Commands use CPUs 50–59, property files, YAML data models and language standards. The scan uses up to four verifiers.
The scan uses --k-induction --max-k-step 1 with an external 30-second limit per task.
Main returned 7,883 TRUE, 841 FALSE, 4,678 UNKNOWN and 1,441 timeouts. No expected-false task returned TRUE.
The sum of task wall times is 64,351.8 seconds. Timed-out solves have no completed solve-time measurement.

The refusal message also covers other loop shapes. Processed-IR call graphs distinguish these cases.
There were 1,265 matching tasks: 1,079 with several outer loops, 164 rejected by main's foreign-loop audit, and 22 with recursion.
No task was refused solely for repeated entry. The 300-second main/change comparison therefore has zero pairs.
There are no newly proved tasks, verdict losses or slower pairs in this empty cohort. This establishes no general regression result.
There are no real-task arrival counts to report. A positive control classifies interval_calls_contexts_safe.c with two potential arrivals.
The scan has 300 timeouts before the first bound and 712 during an unfinished inductive solve; the remaining 429 end elsewhere.
Censored tasks cannot establish absence of other repeated-entry cases.
Detailed commands, task records, verdicts, completed step solve times and comparison files are under scratch/round3.

One isolated diamond run per depth gave these step solve times in seconds: 6: 1.135; 7: 2.509; 8: 8.245; 9: 49.623.
The respective arrival counts are 64, 128, 256 and 512. Walk times are 0.016, 0.038, 0.099 and 0.227 seconds.
All four prove at k=1. Solve ratios for doubled arrivals are 2.21, 3.29 and 6.02.
Arrival probes count activations in the initial k=1 proposal walk, excluding later restarts and bounds.
Each probe uses a separate IR copy with no-op assumption markers; production timings exclude it.
The exported shared term DAG has 27N+5 terms, 42N-1 edges and 4N variables for N arrivals.
There are no global-havoc variables. The 2N phi havocs and 2N nondeterministic variables scale linearly.
The final assertion contains a left-associated 32-bit modular sum of N independent values bounded by 0 and 3.
The sum has N-1 additions. Earlier exits and range hypotheses remain in the shared guards.
The guard prefix occurs on both exit alternatives; the DAG shares it rather than copying an expanded tree.
Fresh-solver component timings isolate the final assertion at 0.066, 1.111, 3.547 and 37.613 seconds.
The candidate check takes 0.136, 0.423, 1.532 and 6.358 seconds. All component queries are UNSAT.
This locates superlinear cost in solver reasoning over guards and bit-vector sums, without superlinear term storage.
No clear encoding mistake was established, so this round makes no verifier change.

Sequential continuation states must remain independent. Sharing two call results excludes the valid results 0 and 1.
A selected proof-only arbitrary state could share variables if all arguments, frame and lifetime constraints are guarded.
Proof-only values must not escape into actual continuation. Sharing requires an audit and was not implemented.
It does not remove independent summands from the continuation assertion.
The Vereda suite passed 3,476 tests with 3 skips in 545.88 seconds; no test failed.
The k-induction subset passed 201 tests with 27 skips in 14.00 seconds; no test failed.
All 12 native AddressSanitizer/UndefinedBehaviorSanitizer runs of the six existing call regressions passed.
Follow-up issues: #1194 (sequential steps for loops in callees: 1,079 of the refused
tasks, 508 expected TRUE). The superlinear solve on repeated guarded sums and
sharing proof-only states matter only for the unadopted change and are not filed.
