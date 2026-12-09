Read-only searches now have an exact summary without an SCEV trip count.
The matcher accepts one simple integer load at an affine index of stride 1 or -1, compared with an invariant value.
Other reads, writes, calls, nonaffine header phis, termination checks, and reusable transition walks keep ordinary handling.
The source must identify one object using incoming nonnull facts; joins between source objects keep ordinary handling.
The walker executes one iteration at arbitrary k. Its prefix requires the actual backedge for every begin <= j < k.
The exit retains the original comparison. This selects the first match and retains checks on every reachable read, including the exit.
An absent sentinel exposes the first invalid read without requiring a normal exit. Bounds, memory safety, and enabled uninitialised-read checks remain.
Camada mkForall works with Bitwuzla and Z3. Lambda equations created during substitution are universally scoped too.
The universal constraint uses private k outside property formulas, whose quantified model evaluation caused problems in Z3.
Native quantification was chosen because existing lazy lambdas define observed indices only; recursive F at symbolic k needs unbounded expansion or a universal definition.
No exact array alternative was implemented or timed. Cached elements permit an exact finite conjunction and first-failure exit expression, without thresholds.
Read checks retain arbitrary reachable k; only normal exits use the first-failure expression. This preserves constant string contents and lengths.

The 19 new fixtures passed 48 Bitwuzla/Z3 runs and 20 native ASan/UBSan runs, with only intended violations.
The final vereda suite passed 3486 tests, with 5 existing marked skips and no failures or timeout skips, in 630.78 s.
The k-induction subset passed 191 tests, with 27 existing marked skips and no failures or timeout skips, in 29.24 s.
The ten earlier timeouts were existing library regression RUN cases: wcslcpy 64/32, wcsdup safe/false, fortify_lcpy 64/32, wcslcat 64/32, strerror, and null_libcall_choice_fail.
The finite-prefix production fix resolves all ten without changing or dropping their fixtures. Paired measurements finish in 0.15–1.84 s on the change.
After the sweep was cancelled, these ten cases were rerun as seven CTest fixtures on CPUs 40-49 with -j2: seven passed, none skipped, in 3.04 s.
No tests changed after the passing full suites. The build uses LLVM 23.1.6 and the shared dependencies specified in the brief.

The scan covered 52264 SV-Benchmarks YAMLs; 45714 source candidates reached classification, with 2711 structural matches including linked models and unvisited functions.
Three compilation errors and two compilation timeouts left applicability unresolved. The user stopped the sweep early; no further sweep runs were launched.
Of 6100 recorded runs, 296 logs without a final verdict were dropped, including capped runs. The retained set has 5804 runs.
Both builds have a completed same-mode pair on 1519 of 2711 planned tasks (56.0%); 1376 tasks have both base and k-induction paired, giving 2895 pairs.
The sweep used CPUs 40-49, four workers, and GNU timeout -s KILL 300. Base unwind was 5, except array_4 at 1100 and standard_sentinel at 100005.
K-induction used --k-induction without --unwind. Times include the C front end. Comparisons below exclude every log without a final verdict.

Six completed pairs changed verdict. All changed from UNKNOWN to the expected verdict; no completed pair changed between opposite definite verdicts. The complete task list follows.
Juliet_Test/CWE122_Heap_Based_Buffer_Overflow---s06---CWE122_Heap_Based_Buffer_Overflow__CWE135_12_bad.yml, base: main UNKNOWN, change FAILED, expected FAILED.
aws-c-common/aws_byte_buf_from_c_str_harness.yml, base: main UNKNOWN, change SUCCESSFUL, expected SUCCESSFUL.
aws-c-common/aws_byte_cursor_from_c_str_harness.yml, base: main UNKNOWN, change SUCCESSFUL, expected SUCCESSFUL.
aws-c-common/aws_string_new_from_c_str_harness.yml, base: main UNKNOWN, change SUCCESSFUL, expected SUCCESSFUL.
aws-c-common/sliced_aws_byte_buf_from_c_str_harness.yml, base: main UNKNOWN, change SUCCESSFUL, expected SUCCESSFUL.
loop-acceleration/array_4.yml, kinduction: main UNKNOWN, change SUCCESSFUL, expected SUCCESSFUL.

The summary was observed on 260 tasks with 467 completed paired modes. Missing markers on interrupted or unsupported walks do not establish nonapplication.
On these pairs, base totals were 44.19 s main and 48.86 s change (224 pairs); k-induction totals were 2964.12 s and 2712.16 s (243 pairs). Combined: 3008.31 s to 2761.02 s, 8.22% less.
For matching definite verdicts alone, base totals were 9.65 s to 9.27 s (46 pairs), and k-induction totals were 2720.83 s to 2712.01 s (242 pairs). There were six newly definite results and zero lost definite results among completed pairs.
array_4.yml uses array_4.i and ILP32: base SUCCESSFUL 0.19 s to 0.15 s; k-induction UNKNOWN 243.29 s to SUCCESSFUL 0.15 s. Maximum child RSS fell from 1197460 KB to 48536 KB in k-induction.
The five largest absolute gains and losses among these completed pairs follow; each is a k-induction run. Differences of a few seconds are single-run observations.
loop-acceleration/array_4.yml: 243.29 s main to 0.15 s change.
Juliet_Test/CWE761_Free_Pointer_Not_at_Start_of_Buffer---CWE761_Free_Pointer_Not_at_Start_of_Buffer__char_environment_65_good.yml: 144.98 s main to 139.55 s change.
Juliet_Test/CWE761_Free_Pointer_Not_at_Start_of_Buffer---CWE761_Free_Pointer_Not_at_Start_of_Buffer__char_environment_66_good.yml: 82.94 s main to 79.53 s change.
Juliet_Test/CWE761_Free_Pointer_Not_at_Start_of_Buffer---CWE761_Free_Pointer_Not_at_Start_of_Buffer__char_environment_67_good.yml: 110.80 s main to 107.58 s change.
aws-c-common/aws_string_new_from_c_str_harness.yml: 2.46 s main to 0.31 s change.
Juliet_Test/CWE761_Free_Pointer_Not_at_Start_of_Buffer---CWE761_Free_Pointer_Not_at_Start_of_Buffer__char_environment_54_good.yml: 145.42 s main to 149.48 s change.
Juliet_Test/CWE761_Free_Pointer_Not_at_Start_of_Buffer---CWE761_Free_Pointer_Not_at_Start_of_Buffer__char_environment_61_good.yml: 144.46 s main to 148.28 s change.
Juliet_Test/CWE761_Free_Pointer_Not_at_Start_of_Buffer---CWE761_Free_Pointer_Not_at_Start_of_Buffer__char_environment_17_good.yml: 145.74 s main to 148.39 s change.
Juliet_Test/CWE761_Free_Pointer_Not_at_Start_of_Buffer---CWE761_Free_Pointer_Not_at_Start_of_Buffer__char_environment_53_good.yml: 143.80 s main to 146.22 s change.
Juliet_Test/CWE761_Free_Pointer_Not_at_Start_of_Buffer---CWE761_Free_Pointer_Not_at_Start_of_Buffer__char_environment_52_good.yml: 143.27 s main to 144.60 s change.

The following 36 shared label disagreements all have main = change = FAILED in k-induction and expected SUCCESSFUL. Only the first has been independently confirmed here.
Each name below expands to Juliet_Test/CWE122_Heap_Based_Buffer_Overflow---s06---CWE122_Heap_Based_Buffer_Overflow__<name>.yml.
Tasks: CWE135_01_good, CWE135_02_good, CWE135_03_good, CWE135_04_good, CWE135_05_good, CWE135_06_good, CWE135_07_good, CWE135_08_good, CWE135_09_good, CWE135_10_good, CWE135_11_good, CWE135_12_good.
Tasks: CWE135_13_good, CWE135_14_good, CWE135_15_good, CWE135_16_good, CWE135_17_good, CWE135_18_good, CWE135_21_good, CWE135_22_good, CWE135_31_good, CWE135_32_good, CWE135_34_good, CWE135_41_good.
Tasks: CWE135_42_good, CWE135_44_good, CWE135_51_good, CWE135_52_good, CWE135_53_good, CWE135_54_good, CWE135_61_good, CWE135_63_good, CWE135_64_good, CWE135_65_good, CWE135_66_good, CWE135_67_good.
For CWE135_01_good, the user's native ASan/LeakSanitizer run confirmed direct leaks of 50 bytes from goodG2B (line 885) and 200 bytes from goodB2G. Main's FALSE_MEMTRACK is correct; this is a label error.
The full paired verdict and timing CSVs and the full-path disagreement list are in scratch/all-paired-results.csv, scratch/timing-changes.csv, and scratch/shared-label-disagreements.txt.

Follow-up issues: Complete measurement-box coverage; resolve five unclassified tasks; support additional reads, compound exits, pointer induction, joined source objects, and reusable transitions; investigate Z3 quantified-lambda SAT performance (a scratch-only experiment timed out and is not a regression fixture).
