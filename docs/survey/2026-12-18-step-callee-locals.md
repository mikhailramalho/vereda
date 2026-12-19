# Private callee output parameters in induction

## First refusal in the sequential nightly

I matched the first named `k-induction with allocation in the loop or its calls`
diagnostic in each log of [run 50214903196](https://github.com/mikhailramalho/vereda/actions/runs/50214903196)
to its BenchExec result by archive, property and YAML name. Counts are
task/property logs. Of 812 logs, 604 expected TRUE. There were 660 timeouts,
106 memory limits and one UNKNOWN, leaving 767 without a verdict, 577 of
which expected TRUE. The other 45 gave 27 TRUE and 18 FALSE.

On 21970e900 I replayed the original commands through IR preparation and
called `framePrivateLocal` on each named alloca. Temporary diagnostics in
`privateArguments` recorded the rejecting use, taking the outer rejection
if a nested check of unread storage also failed. The first blocker depends
on LLVM use order. A rejected store means the destination could not be
proved private, not necessarily that it outlives the frame. The two sites
already admitted by this predicate can still be refused by the walker.

| Baseline reason | Logs | Expected TRUE | Newly admitted | Of these, expected TRUE |
| --- | ---: | ---: | ---: | ---: |
| Unresolved call target declaration | 206 | 179 | 0 | 0 |
| Memory transfer intrinsic | 135 | 82 | 89 | 50 |
| Pointer stored into unverified storage | 102 | 87 | 0 | 0 |
| Pointer comparison | 98 | 67 | 89 | 60 |
| Instrumented check declaration | 95 | 33 | 39 | 22 |
| Defined call argument | 83 | 71 | 0 | 0 |
| Return | 33 | 28 | 0 | 0 |
| Call to linked model | 21 | 21 | 0 | 0 |
| Other declaration | 15 | 15 | 12 | 12 |
| Observed link | 12 | 12 | 0 | 0 |
| Indirect call | 4 | 3 | 0 | 0 |
| Integer address operations | 4 | 3 | 0 | 0 |
| Dynamic alloca | 2 | 2 | 0 | 0 |
| Already admitted | 2 | 1 | 0 | 0 |
| Total | 812 | 604 | 229 | 144 |

One defined call used a byval parameter. The table attributes the rejection
to the actual instruction, including inside models. For instance the null
test inside the integer parser appears under comparisons.

## Admission rule

The largest class with evidence of noncapture was calls to declarations,
including intrinsics and inserted checks. An unknown target by itself
provides no such evidence. A declaration must have a noncapturing argument
according to LLVM. Even then, reading the pointee can expose a stored stack
link. Count a potential read across aliases unless the argument is write-only
or the call touches only inaccessible memory. Direct definitions still go
through the existing body audit. An equality test of the exact stack base
against null can select whether to fill an optional output, without exporting
its address. No library names are needed for either change.

All 55 `xstrtou_range_sfx: e` sites passed the updated capture check, as did
32 of 38 `quotearg_char_mem: options` sites. All 15 `xstrtoimax: t_ptr`
sites now reach an unverified call argument after the inserted check.
The 13 `parse_signal_action_params` and nine `re_compile_internal` sites
likewise reached further call arguments and remained refused.

## End-to-end replay

I ran all 812 commands again with this change, LLVM 23.1.6 and
SV-Benchmarks eb5dbd4c217. The replay kept the property, width, incremental
BMC and k-induction flags of each log. Ten workers each used a 60 second
wall limit including compilation and a 6 GB address-space limit. One
temporary file collision required an isolated rerun. These limits and the
local machine differ from the nightly environment.

Of the 229 newly admitted sites, 210 logs show direct evidence of progress.
88 stopped at a different allocation and 122 reached the inductive step or
another step diagnostic without reporting any allocation refusal. Among the
latter, 28 stopped at a lifetime marker and 15 at recursion. The other 19
of 229 ended before a step diagnostic. They count only as static admissions.
Across the full replay, 515 logs repeated the original named allocation,
126 reported a different allocation and 171 reported no such diagnostic.

The 229 cases included 139 previously unresolved tasks expecting TRUE.
None gained a TRUE verdict. Four previously proved tasks stayed TRUE,
seven kept their FALSE verdicts, 216 timed out and two ran out of memory.
One of the four, Hacl_Streaming_HMAC_Blake2B_32_fixed, now proved by
induction at bound one. Unmodified 21970e900 refused the local m_w in
update_block_503005 and proved this input by complete unwinding at three.

The full replay yielded 27 TRUE, 17 FALSE, 741 timeouts and 27 memory
limits. There were no opposite verdicts or changes of violation type.
Compared to the nightly, iw_cxgb4 went from memory limit to TRUE by
invariant global loads. aws_priority_queue_s_sift_either_harness went
from TRUE to timeout and dvb-ttusb-budget went from FALSE_DEREF to timeout.
I repeated these three on the unmodified and patched local builds. Both
gave the same results as the replay, so none is a demonstrated verdict
change from this patch.

The selected Vereda tests had 1,753 passes and 12 skips. The imported
k-induction selection had 382 passes and 212 skips including
is_pointer_invariant_list, which hit the five-minute group cap and
skipped on a separate run with a 290 second timeout. Both widths prove
the strtoul example by induction, find the failing twin and refuse the
global escape and the copy of a self-link.

Follow-up issues: none
