# Filtered iterations with multiple array outputs

A helper may abort on unacceptable inputs. For example, the loop body
can choose x and y, require x < y and write both values to separate
arrays. Using independent lower endpoints on rejected paths loses the
relation between these arrays.

Build on #2531's shared representative execution and frame check. Admit
read-free, innermost loops with distinct outer objects only when every
store dominates the latch. The frame check still has to establish each
output range and independence. Every completed iteration preserves all
its actual inputs and stores. On paths that cannot complete, use the
same model of the store guards for each output when there are multiple
inputs. The model can belong to another index. This is safe because only
rejected paths use the replacements. Independent endpoints remain a
fallback if the model gives no replacements.

The representative body still checks assertions. The resulting image
may prove safety only. An inconclusive result or potential failure
causes the driver to repeat the walk without these summaries.

## Measurements

I compared release builds with and without this change on #2531 at
aed629220 merged with main 734835047. Each of the 95 array tasks used
its property and data model, incremental BMC with k-induction, two CPUs
and a 60 s limit. The table reports elapsed seconds including the wrapper.

| Task | Base | Filtered | Bound |
| --- | ---: | ---: | ---: |
| array_init_pair_symmetr | timeout | 0.40 | 1 |
| array_init_pair_symmetr2 | timeout | 0.51 | 1 |

Correct verdicts rose from 49 to 51, with zero wrong answers on either
build. All 44 other timeouts were unchanged. Summed elapsed time fell
from 2792.26 to 2674.77 s. After merging main 7da19ffa1 locally, both
tasks still proved at bound 1 and all 26 filtered and multi-output
regression cases passed.

The focused regression selection passed 866 tests and skipped 20,
including a rerun of four standalone targets after building them.
There were no failures. An additional 90 runs across ILP32 and LP64
varied five input guards, three output maps and three postconditions.
All agreed with summaries disabled, with 16 safe and 74 unsafe results.
The checked-in controls cover a safe relation, a body violation,
a conditional store and independent values from different iterations.

Follow-up issues: none
