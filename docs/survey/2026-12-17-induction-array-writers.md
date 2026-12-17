# Complete array writers in the inductive step (#1206)

The first step for loop-acceleration/array_2-2 selects the copy. It unrolls
that loop from an arbitrary header and takes the two-store initializer as a
transition. The initial step still fails at k = 1. Since the
[earlier experiment](2026-12-12-step-array-summaries.md), main has gained
[written prefixes](2026-12-12-written-prefixes.md). The retry with that
invariant proves the copy at k = 1 on main and here.

The selected writer keeps its arbitrary header. At entry to a preceding or
nested writer, the step now tries the existing BMC summary. Its representative
iteration carries the normal checks and its lambda supplies the array to the
remaining walk. The surrounding iteration still determines whether checks
are assumptions or goals. The enclosing havoc plan still sees the writes.
A writer needing a dynamic frame proof falls back as before, as does a
summary that would depend on an abstract child exit. Explicit unroll
pragmas, uninitialized-value checking and --no-summarize-array-loops
continue to exclude writer summaries.

A later sequential loop has a separate step. Rebuilding its summary at
each selected exit duplicated work in the earlier experiment, so the
walker still cuts there. When that later loop is selected, its step can
now see the earlier writer's complete effect.

## Results

Base 10ecaa66 and the change ran on all 165 unreach-call tasks in the four
directories at sv-benchmarks eb5dbd4c217. Each run used the YAML data model,
--property-file unreach-call.prp --incremental-bmc --k-induction
--max-k-step 2049, a 3 GiB address limit and 10 s wall limit including
compilation. Ten workers shared CPUs 0–9. Builds or tests overlapped parts
of the runs, so wall times show the observed cost under load and cannot
establish a speedup. Each count gives TRUE / FALSE / UNKNOWN / timeout.
All definitive verdicts agreed with the task metadata.

| Family | Base | Change | Base wall sum (s) | Change wall sum (s) |
|---|---|---|---:|---:|
| loop-acceleration | 22/17/0/4 | 22/18/0/3 | 73.90 | 47.67 |
| array-examples | 38/10/0/41 | 38/10/15/26 | 433.67 | 382.97 |
| array-programs | 0/0/0/16 | 1/0/0/15 | 160.13 | 150.73 |
| array-industry-pattern | 1/3/7/6 | 1/3/6/7 | 84.19 | 90.42 |

In a serial repeat with a 20 s cap, copysome1-1 went from UNKNOWN at
2049 (11.57 s) to TRUE at 1 (0.42 s). Its checker sees the entire
conditional copy, including the unchanged element. The apparent gain on
array_2-1 was a timeout boundary effect. Both found the error (10.44 and
10.14 s). Both proved array_2-2 at 1 (0.68 and 0.47 s).

The new shifted masked initializer and nested copy tests went from UNKNOWN
to TRUE at 1 on 32-bit. Both also prove on 64-bit. A second outer visit
exposes a failing check inside a nested writer on both models.

## Bound and wall time for each TRUE

| Task | Base k | Base s | Change k | Change s |
|---|---:|---:|---:|---:|
| array-examples/data_structures_set_multi_proc_trivial_ground | 1 | 0.78 | 1 | 0.32 |
| array-examples/sanfoundry_24-1 | 1 | 0.58 | 1 | 0.42 |
| array-examples/sanfoundry_43_ground | 1 | 0.62 | 1 | 0.32 |
| array-examples/standard_copy1_ground-1 | 1 | 0.43 | 1 | 0.22 |
| array-examples/standard_copy2_ground-2 | 1 | 0.42 | 1 | 0.22 |
| array-examples/standard_copy3_ground-1 | 1 | 0.42 | 1 | 0.22 |
| array-examples/standard_copy4_ground-1 | 1 | 0.42 | 1 | 0.22 |
| array-examples/standard_copy5_ground-1 | 1 | 0.47 | 1 | 0.37 |
| array-examples/standard_copy6_ground-2 | 1 | 0.48 | 1 | 0.27 |
| array-examples/standard_copy7_ground-2 | 1 | 0.37 | 1 | 0.27 |
| array-examples/standard_copy8_ground-1 | 1 | 0.42 | 1 | 0.22 |
| array-examples/standard_copy9_ground-2 | 1 | 0.52 | 1 | 0.22 |
| array-examples/standard_copyInitSum2_ground-2 | 1 | 0.47 | 1 | 0.22 |
| array-examples/standard_copyInitSum3_ground | 1 | 0.52 | 1 | 0.22 |
| array-examples/standard_copyInitSum_ground | 1 | 0.53 | 1 | 0.21 |
| array-examples/standard_copyInit_ground | 1 | 0.47 | 1 | 0.22 |
| array-examples/standard_init1_ground-2 | 1 | 0.42 | 1 | 0.22 |
| array-examples/standard_init2_ground-2 | 1 | 0.37 | 1 | 0.22 |
| array-examples/standard_init3_ground-2 | 1 | 0.42 | 1 | 0.22 |
| array-examples/standard_init4_ground-2 | 1 | 0.52 | 1 | 0.22 |
| array-examples/standard_init5_ground-1 | 1 | 0.47 | 1 | 0.22 |
| array-examples/standard_init6_ground-2 | 1 | 0.57 | 1 | 0.22 |
| array-examples/standard_init7_ground-2 | 1 | 0.52 | 1 | 0.22 |
| array-examples/standard_init8_ground-2 | 1 | 0.57 | 1 | 0.22 |
| array-examples/standard_init9_ground-2 | 1 | 0.52 | 1 | 0.22 |
| array-examples/standard_palindrome_ground | 1 | 0.42 | 1 | 0.22 |
| array-examples/standard_reverse_ground | 1 | 0.37 | 1 | 0.22 |
| array-examples/standard_strcpy_ground-1 | 1 | 0.52 | 1 | 0.62 |
| array-examples/standard_two_index_01 | 1 | 0.62 | 1 | 0.58 |
| array-examples/standard_two_index_02 | 1 | 0.42 | 1 | 0.43 |
| array-examples/standard_two_index_03 | 1 | 0.52 | 1 | 0.42 |
| array-examples/standard_two_index_04 | 1 | 0.47 | 1 | 0.47 |
| array-examples/standard_two_index_05 | 1 | 0.48 | 1 | 0.57 |
| array-examples/standard_two_index_06 | 1 | 0.47 | 1 | 0.42 |
| array-examples/standard_two_index_07 | 1 | 0.43 | 1 | 0.37 |
| array-examples/standard_two_index_08 | 1 | 0.62 | 1 | 0.57 |
| array-examples/standard_two_index_09 | 1 | 0.62 | 1 | 0.37 |
| array-examples/standard_vector_difference_ground | 1 | 0.52 | 1 | 0.62 |
| array-industry-pattern/array_of_struct_break | 1 | 0.27 | 1 | 0.67 |
| array-programs/copysome1-1 | timeout | 10.01 | 1 | 0.57 |
| loop-acceleration/array_1-2 | 1 | 1.35 | 1 | 0.23 |
| loop-acceleration/array_2-2 | 1 | 1.36 | 1 | 0.28 |
| loop-acceleration/array_2-2-simple | 1 | 1.31 | 1 | 0.18 |
| loop-acceleration/array_3-1 | 1 | 1.28 | 1 | 0.23 |
| loop-acceleration/array_4 | 1 | 1.3 | 1 | 0.22 |
| loop-acceleration/const_1-1 | 1 | 1.22 | 1 | 0.22 |
| loop-acceleration/diamond_1-1 | 50 | 1.93 | 50 | 0.72 |
| loop-acceleration/diamond_2-2 | 6 | 0.69 | 6 | 0.37 |
| loop-acceleration/functions_1-1 | 1 | 0.63 | 1 | 0.32 |
| loop-acceleration/multivar_1-1 | 1 | 0.53 | 1 | 0.27 |
| loop-acceleration/nested_1-1 | 1 | 0.67 | 1 | 0.32 |
| loop-acceleration/overflow_1-1 | 1 | 0.63 | 1 | 0.32 |
| loop-acceleration/phases_2-2 | 1 | 0.68 | 1 | 0.27 |
| loop-acceleration/simple_1-2 | 1 | 0.68 | 1 | 0.32 |
| loop-acceleration/simple_1-2_abstracted | 1 | 0.43 | 1 | 0.27 |
| loop-acceleration/simple_2-1 | 1 | 0.68 | 1 | 0.22 |
| loop-acceleration/simple_2-1_abstracted | 1 | 0.62 | 1 | 0.42 |
| loop-acceleration/simple_3-2 | 1 | 0.67 | 1 | 0.27 |
| loop-acceleration/simple_4-2 | 1 | 0.48 | 1 | 0.31 |
| loop-acceleration/simple_4-2_abstracted | 1 | 0.57 | 1 | 0.27 |
| loop-acceleration/underapprox_1-2 | 1 | 0.47 | 1 | 0.26 |
| loop-acceleration/underapprox_2-2 | 1 | 0.53 | 1 | 0.27 |

Follow-up issues: #1994.
