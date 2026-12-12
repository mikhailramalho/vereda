# Array summaries in the inductive step

Issue #1206 asks the inductive step to use the array loop summaries that BMC
already uses, so that array_2-2 proves at a small depth. A partial patch on main
at d2e0cc98 let the step summarise array loops it does not induct on. It proved
two new small tests, gained no task on a 60-task sample, and made array_2-2 at
bound 1024 7.6 times slower. It was not adopted. A full fix needs a relational
array invariant, or a separate proof for the complete loop.

## What the patch did

The driver stopped turning summaries off for all inductive walks. Before cutting
a sibling loop or abstracting an inner loop, the walker tried the existing BMC
summary. The selected loop still went to induction first. A summary applied
only at iteration zero and could not contain the selected header, so each
summarised loop ran in full from an entry that the walked prefix, suffix or
body reached; no prefix before the arbitrary header was rebuilt as though it
had run. The induction audit kept its rules: the selected outer loop must be
entered once, and loops called from its body count as inner loops.

The BMC rules for which loops qualify stayed in force: explicit pragma bounds,
uninitialized-read checks, summary shape recognition, and full unrolling of
bounded inner loops within one representative iteration. The same `summarise`
code walked a nondeterministic representative index, emitted its usual access,
index arithmetic, overflow and assertion checks, and built the same array
lambda. `anyIteration` still computed its havoc plan from `analysis::loopWrites`
over the original IR, nested loops and calls included. Writes in a complete
prefix or suffix ran there; inner summary writes stayed in the enclosing loop's
havoc set.

## Why array_2-2 still does not prove

The per-loop steps from #1116 add an obligation the patch cannot meet.
LoopInfo lists the copy loop before the initialization loop, so the first step
inducts on the copy. It walks the two-store initialization loop before it as a
transition from an arbitrary header, and unrolls the copy for the step depth
rather than cutting it as a sibling. The arbitrary pre-state does not make the
parts of the two arrays copied so far equal, and summarising other loops cannot
supply that relation at small depths. Summarising the selected copy from its
original entry would throw away the arbitrary header, which is not a sound
inductive step.

A walk of the reduced test confirmed the order: the initialization header comes
first as a loop with no matching summary, then the copy header as the selected
loop. Bounds one to three stay inconclusive with and without the patch, on the
reduced test and on array_2-2 alike. Plain BMC proves array_2-2 at bound 2049
with one summary either way (0.126 s without the patch, 0.197 s with it).

A full fix needs one of two things: a relational array invariant that says the
copied prefix of the two arrays is equal, or a separate proof obligation for a
loop that runs in full, so the step can take its effect as given.

## Deep-bound cost

Each run jumps from bound one straight to the given bound. Times are the
verifier's own totals.

| Induction bound | Without patch | With patch |
| --- | --- | --- |
| 1023 | UNKNOWN, 0.762 s | UNKNOWN, 0.776 s |
| 1024 | SUCCESSFUL, 1.036 s | SUCCESSFUL, 7.911 s |

Another run at 1024 gave 0.871 and 6.502 s. Peak memory rose from 146 to
423 MB. The copy step walked in 0.362 and 0.333 s; the initialization step that
follows walked in 0.096 and 7.033 s, because its exits now built full copy
summaries instead of cutting the sibling loop. Making this cheap at deep bounds
would need a way to batch exits or reuse their effects across memory states.

## Tests

The patch added these tests, each run at 32 and 64 bits under unreach-call.
The false twin jumps from bound one to the completing bound 2049, since an
inductive countermodel alone must never be reported as a reachable error.

| Test | Purpose | Result |
| --- | --- | --- |
| kinduction_array_summary_true | Exact two-loop shape | Still unproved, KNOWNBUG |
| kinduction_array_summary_false | Reachable false twin | Reports the error, as on main |
| kinduction_array_summary_selected | A summarisable selected loop keeps its arbitrary header | UNKNOWN through bound three, as on main |
| kinduction_array_summary_nested_true | A complete inner copy proves equality inside the selected outer loop | Proves; main does not |
| kinduction_array_summary_prefix_true | A complete copy before a checking loop proves equality there | Proves; main does not |
| kinduction_array_summary_footprint_false | Inner summary writes stay in the outer havoc set | Reports the error, as on main |

Compiled natively with ASan and UBSan, both false tests reach the error and the
safe tests end normally. The rest of the suite passed, except one existing
nonincremental return-address test that also runs past 20 seconds on main.

## Sample

Fifteen unreach-call tasks per family were taken at even steps through the
sorted YAML names of sv-benchmarks 7512b3bc770, without regard to outcome. Each
task ran at `-m32` with `--incremental-bmc --k-induction` under a 60-second
limit, compilation included.

Counts are SUCCESSFUL / FAILED / UNKNOWN / TIMEOUT / ERROR. Wall sums add the
task times, timeouts included.

| Family | Before counts | After counts | Before wall sum, s | After wall sum, s |
| --- | --- | --- | ---: | ---: |
| loop-acceleration | 6/8/0/1/0 | 6/8/0/1/0 | 66.60 | 69.35 |
| array-examples | 7/2/0/6/0 | 7/2/0/6/0 | 361.53 | 362.23 |
| array-programs | 4/0/0/11/0 | 4/0/0/11/0 | 776.38 | 775.31 |
| array-industry-pattern | 2/3/0/10/0 | 2/3/0/10/0 | 637.07 | 637.71 |
| Total | 19/13/0/28/0 | 19/13/0/28/0 | 1841.58 | 1844.61 |

No verdict changed, and neither run gave a wrong definitive verdict.

| Task | Expected | Before verdict and seconds | After verdict and seconds |
| --- | --- | --- | --- |
| loop-acceleration/array_1-1.yml | false | FAILED 0.16 | FAILED 0.17 |
| loop-acceleration/array_2-1.yml | false | FAILED 4.38 | FAILED 6.23 |
| loop-acceleration/array_3-1.yml | true | SUCCESSFUL 0.16 | SUCCESSFUL 0.17 |
| loop-acceleration/const_1-1.yml | true | SUCCESSFUL 0.16 | SUCCESSFUL 0.16 |
| loop-acceleration/diamond_1-1.yml | true | SUCCESSFUL 0.27 | SUCCESSFUL 0.30 |
| loop-acceleration/functions_1-1.yml | true | TIMEOUT 60.01 | TIMEOUT 60.01 |
| loop-acceleration/multivar_1-2.yml | false | FAILED 0.16 | FAILED 0.15 |
| loop-acceleration/overflow_1-1.yml | true | SUCCESSFUL 0.17 | SUCCESSFUL 0.23 |
| loop-acceleration/phases_2-1.yml | false | FAILED 0.16 | FAILED 0.24 |
| loop-acceleration/simple_1-1_abstracted.yml | false | FAILED 0.16 | FAILED 0.30 |
| loop-acceleration/simple_2-1.yml | true | SUCCESSFUL 0.16 | SUCCESSFUL 0.25 |
| loop-acceleration/simple_3-1.yml | false | FAILED 0.16 | FAILED 0.27 |
| loop-acceleration/simple_4-1_abstracted.yml | false | FAILED 0.16 | FAILED 0.29 |
| loop-acceleration/underapprox_1-1.yml | false | FAILED 0.16 | FAILED 0.27 |
| loop-acceleration/underapprox_2-2.yml | true | SUCCESSFUL 0.16 | SUCCESSFUL 0.32 |
| array-examples/data_structures_set_multi_proc_ground-1.yml | false | TIMEOUT 60.00 | TIMEOUT 60.01 |
| array-examples/sanfoundry_24-1.yml | true | SUCCESSFUL 0.17 | SUCCESSFUL 0.24 |
| array-examples/sorting_selectionsort_2_ground.yml | false | TIMEOUT 60.00 | TIMEOUT 60.01 |
| array-examples/standard_copy1_ground-1.yml | true | SUCCESSFUL 0.16 | SUCCESSFUL 0.22 |
| array-examples/standard_copy4_ground-2.yml | false | TIMEOUT 60.00 | TIMEOUT 60.01 |
| array-examples/standard_copy7_ground-2.yml | true | SUCCESSFUL 0.18 | SUCCESSFUL 0.25 |
| array-examples/standard_copyInitSum2_ground-2.yml | true | SUCCESSFUL 0.16 | SUCCESSFUL 0.23 |
| array-examples/standard_init2_ground-1.yml | false | FAILED 0.17 | FAILED 0.25 |
| array-examples/standard_init5_ground-1.yml | true | SUCCESSFUL 0.16 | SUCCESSFUL 0.28 |
| array-examples/standard_init8_ground-1.yml | false | FAILED 0.16 | FAILED 0.25 |
| array-examples/standard_minInArray_ground-2.yml | true | TIMEOUT 60.00 | TIMEOUT 60.01 |
| array-examples/standard_reverse_ground.yml | true | SUCCESSFUL 0.17 | SUCCESSFUL 0.29 |
| array-examples/standard_strcmp_ground.yml | true | TIMEOUT 60.00 | TIMEOUT 60.01 |
| array-examples/standard_two_index_04.yml | true | SUCCESSFUL 0.17 | SUCCESSFUL 0.17 |
| array-examples/standard_vector_difference_ground.yml | true | TIMEOUT 60.01 | TIMEOUT 60.00 |
| array-programs/copysome1-1.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-programs/copysome1-2.yml | false | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-programs/copysome2-1.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-programs/copysome2-2.yml | false | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-programs/partial_mod_count_1.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-programs/partial_mod_count_2.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-programs/partial_mod_count_3.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-programs/partial_mod_count_4.yml | true | TIMEOUT 60.01 | TIMEOUT 60.00 |
| array-programs/partial_mod_count_5.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-programs/partial_mod_count_limited_1.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-programs/partial_mod_count_limited_2.yml | true | SUCCESSFUL 23.23 | SUCCESSFUL 21.60 |
| array-programs/partial_mod_count_limited_3.yml | true | SUCCESSFUL 24.71 | SUCCESSFUL 24.21 |
| array-programs/partial_mod_count_limited_4.yml | true | SUCCESSFUL 31.59 | SUCCESSFUL 33.34 |
| array-programs/partial_mod_count_limited_5.yml | true | SUCCESSFUL 36.81 | SUCCESSFUL 36.12 |
| array-programs/partial_mod_count_limited_gen.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-industry-pattern/array_assert_loop_dep.yml | false | FAILED 0.17 | FAILED 0.17 |
| array-industry-pattern/array_monotonic.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-industry-pattern/array_mul_init.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-industry-pattern/array_of_struct_break.yml | true | TIMEOUT 60.01 | TIMEOUT 60.01 |
| array-industry-pattern/array_of_struct_loop_dep.yml | false | FAILED 0.15 | FAILED 0.15 |
| array-industry-pattern/array_of_struct_ptr_cond_init.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-industry-pattern/array_of_struct_ptr_flag_init.yml | true | SUCCESSFUL 4.88 | SUCCESSFUL 5.10 |
| array-industry-pattern/array_of_struct_ptr_mul_init.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-industry-pattern/array_of_struct_single_elem_init.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-industry-pattern/array_ptr_partial_init.yml | true | SUCCESSFUL 3.92 | SUCCESSFUL 4.04 |
| array-industry-pattern/array_ptr_single_elem_init-1.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-industry-pattern/array_ptr_single_elem_init-2.yml | false | FAILED 27.92 | FAILED 28.20 |
| array-industry-pattern/array_range_init.yml | false | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-industry-pattern/array_shadowinit.yml | true | TIMEOUT 60.00 | TIMEOUT 60.00 |
| array-industry-pattern/check_removal_from_set_after_insertion.yml | false | TIMEOUT 60.00 | TIMEOUT 60.01 |

Follow-up issues: #1206 stays open for array_2-2 at small depth (a relational array invariant or a separate proof of the complete loop) and for cheap summaries at deep bounds; #1617.
