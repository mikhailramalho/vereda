# Read-only array reductions with a bounded transition

The first scan of array_min_and_copy_shift_sum_add filters its inputs and
keeps a minimum. The second subtracts it from each element. The last
accumulates those differences plus the loop index. A modular sum alone
cannot show that the result is nonnegative. It needs the pointwise
ordering, bounds on element values and a bound on the total change.

## Proof

Use the existing proof-only reduction path for a single unresolved
integer accumulator in a read-only scan. Probe the real transition with
an arbitrary accumulator and index. A single back edge supplies the
next value and its guard. A completed loop satisfies the transition on
each iteration. A separate representative walk retains the original
checks with an unrestricted partial accumulator, including checks that
fail before an assumption.

* For an increment, prove that the modular difference is between zero
  and an unsigned limit. The final modular difference is at most the
  number of trips times the limit, computed in the sum of the two
  widths. This remains a safe upper bound after wraparound.
* For an extremum, prove the actual update is signed minimum or maximum
  of the previous value and the corresponding element on every back
  edge. Bound the magnitude of each accepted element. Check that the
  complete prefix fits an independent object. Then the result is either
  the seed or a bounded element, and it bounds each scanned element in
  the appropriate direction. An empty scan keeps the seed.

Use a memory lambda to express the pointwise fact. Replace an element
only if it violates that fact. The lambda preserves the original bytes
and provenance everywhere on every real completed execution. This lets
later summaries consume the relation without quantified assertions.
The standard exact walk handles a rejected proof or potential violation.

## Validation

Release builds against main 7da19ffa1 used the 95 array tasks, their
declared architectures and properties, incremental BMC with k-induction,
two CPUs each and 60 seconds per task. The minimum task went from a
timeout at 60.19 s and 151584 KiB to a proof at bound 1 in 0.41 s and
49172 KiB, including the wrapper.

Correct verdicts rose from 48 to 49 with no wrong answers on either
build. The other 46 timeouts were unchanged. Summed elapsed time fell
from 2855.55 s to 2791.28 s.

ILP32 and LP64 differential tests compared both orderings, two filters,
three updates and four postconditions. All 96 variable-length cases
(16 safe, 80 unsafe) and 96 fixed-size controls (22 safe, 74 unsafe)
agreed with summaries disabled. The checked-in tests cover minimum,
maximum, an omitted update, a check before the filter and unsigned wrap.

The dynamic frame regression now also succeeds in the base walk.
It requests SMT dumping to keep checking the original inductive step.

The focused regression selection passed 863 cases with 20 skips after
rebuilding two standalone targets and rerunning the dynamic frame test.
All 272 selected induction checks passed, including both word sizes of
the dynamic frame case. The ten new controls also passed separately.

Follow-up issues: none
