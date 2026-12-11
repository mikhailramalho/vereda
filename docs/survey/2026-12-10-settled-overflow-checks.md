# Overflow checks that branch conditions settle (#1383)

In BenchExec run 48519044651 (main at 7ce3aa8a, `--incremental-bmc --k-induction`, 60 s),
72 NoOverflows-Memory tasks that ESBMC answers (all true, about 1 s each) got no answer
from Vereda. They are loops over an array of nondet length, or of a million elements.
On main at f097650d all 72 reproduce.

## Where the runs go

Under no-overflow the walker's only checks are clang's sanitizer traps and the unwinding
assertions. Access checks are not made (`accessChecked`), and they cut no path anyway, so
an out-of-bounds access met on the way is walked through, not pruned. Memory matters to
the property only where a loaded value feeds a check or an exit test.

The base case cannot finish: the bound reaches 2,047 to 32,767 in 60 s (a million in
partial_lesser_bound, which then runs out of memory), with IR preparation at 0.006 to
0.02 s and the rest split between walk and solve. The inductive step never runs. Its
first walk, at k = 1, throws Unsupported, and the run is plain incremental BMC from then
on. By message, over the 72:

| refusal | tasks |
|---|---:|
| a loop transition writing an object that may hold pointers | 36 |
| a loop write whose base may be null or outside the program | 16 |
| k-induction with an external call in the loop | 13 |
| k-induction needs one unnested loop, entered once | 5 |
| k-induction with a lifetime-changing intrinsic | 1 |
| none; the step is inconclusive up to k = 1001 (rev-2-n-u) | 1 |

The first is the alloca handed to a string function (which often subtracts pointers, so
the address is exposed for real), the second malloc's result, whose null arm the loop
guard does not exclude, the third malloc in the body, the fourth a loop in a function
called three times. Each is its own piece of work, and none is what ESBMC's proof rests
on: the checks in these programs hold for a reason inside their own iteration, `i + 1`
under `i < n`, `n - 1` after `n >= 1`.

## The change

`settleOverflowChecks` (src/ir/load.cpp) runs last in IR preparation. For each
`llvm.*.with.overflow` call it asks LazyValueInfo for the ranges of the two operands at
the call, and when no pair of values in them overflows
(`ConstantRange::makeGuaranteedNoWrapRegion`, as CorrelatedValuePropagation's
`willNotOverflow`) it sets the overflow bit to false and removes the trap. When no trap is
left, #870's answer applies: "No overflow check is left after IR preparation", with no
walk.

What the ranges rest on: branch conditions and constants. It runs after the last
`stripUBAssumptions`, so no poison flag, range or attribute is read; ranges that may
include undef are refused (`UndefAllowed` false); a function with an `llvm.assume` is
skipped, since LazyValueInfo takes the assumption as known and the walker does not; and
it does not run under `--multi-property`, where the walk goes on past a failed check with
the wrapped result, so the branch into a trap bounds nothing after it
(`sanitizer_overflow_multi_property_fail` caught this). A range through a division, a
shift or a bit count leaves out the results LLVM calls poison (a zero divisor,
`INT_MIN / -1`, an oversized shift, `abs` of `INT_MIN`), and the walker goes on with a
value there when that operation's own check is off, so a function holding one that can be
poison (anything but a division or shift by a safe constant) is skipped whole. An empty
range, LazyValueInfo's unreachable code, settles nothing.

It runs last because a global counter is a register only after `promoteEntryGlobals`
(array-lopstr16), and InstCombine is not run again after that, so the function folds the
branch and deletes the trap block itself.

## Results

60 s, 6 GB, two runs at a time on a loaded machine, so times are rough:

| | answered of 72 | wrong |
|---|---:|---:|
| main f097650d | 0 | 0 |
| this change | 49 | 0 |

All 49 are true, as their .yml says, by "No overflow check is left", in well under a
second each. The 23 left keep some check: 19 one that the branch conditions on its path
do not settle, such as a sum of array elements or an index under a relational guard
(bAnd5, bor5, xor5, max, the four sorts, rewrev, tcpy, poly1, pnr3-5, revcpyswp2,
rev-2-n-u, realloc-2, openbsd_cstrncat, HarrisLalNoriRajamani), and four (pnr2, skipped, skippedu, test-0504_1) that
LLVM's whole CorrelatedValuePropagation pass does settle, because it marks a proved
`i + 1` as `nsw` and then bounds the counter from below through its phi, and folds the
`icmp` form InstCombine gives a check on `2 * i`.

## Not adopted

Running `correlated-propagation` itself: it also rewrites divisions, extensions and
switches and adds poison flags, for four more tasks. Lifting the step's refusals: four
separate changes, each needed by fewer tasks than this one answers.

Follow-up issues: none filed (the agent rules forbid it). Candidates: proved `nsw`
feeding the ranges and the `icmp` form of a check (4 tasks); a non-null malloc base in
`loopScalarObjects` (16 refusals); callee and pointer-difference uses in
`holdsNoPointers` (36 refusals); the step for a loop entered more than once (5).
