# Remove boundedInner (#1910)

Deleted the summary flag, the matcher's store-only gate for nested loops,
and the walker's conditional wrapper. Local subloops and loops in audited
callees now feed the existing #1884 SCEV constant-maximum path directly.
Its existing support limit, explicit unwind and pragma checks, and #1807
frame proof are unchanged. No replacement shape, cap, option, or time limit
was introduced. Also deleted the obsolete eager post-order cache traversal:
the matcher no longer reads subloop summaries. No helper, option, or unit
test exclusively served the removed flag. Behavioral regressions remain
relevant to the general mechanism and were retained.

The focused selection covers nested stores, matrix reductions, frame
obligations, row/column summaries, suffixes, and count-only outer loops:
45 files, 70 configurations. The changed build passes all 67 active
configurations; the three existing FUTURE configurations retain FAILED:
`summary_count_nested`, `summary_count_outer`, and `summary_count_outer_fail`.
No answer was lost and no test expectation or mode was changed. The removal
also lets outer loops whose inner loop stores nothing be summarised: a review
with eleven safe/false twin pairs found four safe twins proved and three false
twins refuted that main left UNKNOWN, at both widths, and no answer lost.

The fixed SV-Benchmarks sample contains 40 tasks: ten each from
array-multidimensional, array-examples, array-tiling, and loops. Selection
grepped for two loop headers within twelve lines and an indexed assignment,
then took the first ten sorted candidates with unreach-call metadata per
family. This textual selection includes sequential-loop controls such as
the string-inversion tasks. Each task uses its metadata input and data
model, the unreach-call property, and the BenchExec XML's incremental BMC
and k-induction flags. Each run has 60 seconds.

Both binaries give 18 SUCCESSFUL, 2 FAILED, and 20 timeouts. All 20 answered
tasks are kept, zero answers are lost, and every answer agrees with the
benchmark metadata. Task names and before/after results follow.

| Task | Main | Change |
| --- | --- | --- |
| `array-multidimensional/add-2-n-u.c` | TIMEOUT | TIMEOUT |
| `array-multidimensional/add-3-n-u.c` | SUCCESSFUL | SUCCESSFUL |
| `array-multidimensional/copy-2-u.c` | SUCCESSFUL | SUCCESSFUL |
| `array-multidimensional/copy-3-n-u.c` | SUCCESSFUL | SUCCESSFUL |
| `array-multidimensional/copy-partial-2-n-u.c` | SUCCESSFUL | SUCCESSFUL |
| `array-multidimensional/copy-partial-3-u.c` | SUCCESSFUL | SUCCESSFUL |
| `array-multidimensional/diff-2-n-u.c` | TIMEOUT | TIMEOUT |
| `array-multidimensional/diff-3-n-u.c` | SUCCESSFUL | SUCCESSFUL |
| `array-multidimensional/init-2-n-u.c` | SUCCESSFUL | SUCCESSFUL |
| `array-multidimensional/init-3-u.c` | SUCCESSFUL | SUCCESSFUL |
| `array-examples/data_structures_set_multi_proc_ground-1.c` | TIMEOUT | TIMEOUT |
| `array-examples/data_structures_set_multi_proc_ground-2.c` | TIMEOUT | TIMEOUT |
| `array-examples/data_structures_set_multi_proc_trivial_ground.c` | SUCCESSFUL | SUCCESSFUL |
| `array-examples/relax-2-2.c` | TIMEOUT | TIMEOUT |
| `array-examples/sanfoundry_02_ground.c` | TIMEOUT | TIMEOUT |
| `array-examples/sanfoundry_10_ground.c` | TIMEOUT | TIMEOUT |
| `array-examples/sanfoundry_24-1.c` | SUCCESSFUL | SUCCESSFUL |
| `array-examples/sanfoundry_27_ground.c` | TIMEOUT | TIMEOUT |
| `array-examples/sanfoundry_43_ground.c` | SUCCESSFUL | SUCCESSFUL |
| `array-examples/sorting_bubblesort_2_ground.c` | TIMEOUT | TIMEOUT |
| `array-tiling/nr2.c` | TIMEOUT | TIMEOUT |
| `array-tiling/nr3.c` | TIMEOUT | TIMEOUT |
| `array-tiling/nr4.c` | TIMEOUT | TIMEOUT |
| `array-tiling/nr5.c` | TIMEOUT | TIMEOUT |
| `array-tiling/poly1.c` | SUCCESSFUL | SUCCESSFUL |
| `array-tiling/poly2.c` | SUCCESSFUL | SUCCESSFUL |
| `array-tiling/revcpyswp2.c` | TIMEOUT | TIMEOUT |
| `array-tiling/rew.c` | TIMEOUT | TIMEOUT |
| `array-tiling/rewnif.c` | TIMEOUT | TIMEOUT |
| `array-tiling/rewnifrev.c` | TIMEOUT | TIMEOUT |
| `loops/compact.c` | TIMEOUT | TIMEOUT |
| `loops/eureka_01-2.c` | SUCCESSFUL | SUCCESSFUL |
| `loops/eureka_05.c` | SUCCESSFUL | SUCCESSFUL |
| `loops/heavy-1.c` | TIMEOUT | TIMEOUT |
| `loops/heavy-2.c` | SUCCESSFUL | SUCCESSFUL |
| `loops/insertion_sort-1-2.c` | FAILED | FAILED |
| `loops/insertion_sort-2-2.c` | TIMEOUT | TIMEOUT |
| `loops/invert_string-1.c` | FAILED | FAILED |
| `loops/invert_string-3.c` | SUCCESSFUL | SUCCESSFUL |
| `loops/lu.cmp.c` | SUCCESSFUL | SUCCESSFUL |

`ctest -L vereda` passes.

No general fix is needed to recover an answer lost by this deletion.
The existing count-only FUTURE cases still need general composition of
inner-loop exit recurrences, rather than a restored store-loop shape.
The twenty unanswered benchmark tasks were already unanswered on main;
this measurement does not establish a specific recovery mechanism for them.

Follow-up issues: #1903 (count-only nests).
