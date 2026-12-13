# Checking the untouched part of an array at loop headers (#378)

At the header of a forward writer, earlier iterations can have changed
elements below the counter. Forgetting only the suffix starting at the
counter would retain stale entry values for those earlier writes. The
[affine transition](2026-12-07-loop-prefix-havoc.md) already preserves the
unreached suffix when SCEV supplies a suitable bound and recurrence.
With an increment of either one or two, the address need not be affine.
An arbitrary stored value also defeats the
[written-value proposal](2026-12-12-written-prefixes.md).

## Invariant

For entry counter lo and current counter i, let j be the unsigned byte
offset divided by the store size. For every offset, either lo <= j < i
or the data at that offset equals the loop entry snapshot. This allows
holes in the prefix. At the arbitrary header, keep the ordinary transition
data inside the interval and select the snapshot outside. In particular,
any narrower affine havoc still applies inside. Provenance, lifetime and
initialization remain those of the ordinary transition.

The same predicate guards the hypothesis and its check. The memory layer
converts an element-array index back to a byte offset. The predicate is
constant across each element because the existing admission check requires
matching element widths. Byte arrays use each byte's offset. Comparisons
zero-extend to the wider of pointer and counter widths. A fresh offset
can witness any violation without quantifiers.

Check the claim and existing counter bounds on every entry arrival and
again on every back edge after one real iteration from the hypothetical
header. A zero advance can refute preservation by leaving a changed slot
at the current index. A refutation discards the candidate and rebuilds
the dependent step. No assumption of progress, store execution, absence
of aliasing or non-wrapping arithmetic comes from the source pattern.
The reachable base checks still run.

The proposal has its own identity. An exact equality already checks the
frame, so the separate proposal can wait until that equality is dropped.
A mask bound only constrains reached elements and can be checked alongside
the frame. Each sequential transition uses its own entry snapshot.

## Scope

This reuses the induction retry for unnested loops with one integer header
phi and a single simple integer store indexed by that phi. The existing
constant nonnegative start, concrete base at offset zero and compatible
storage requirements apply. Field partitions and uninitialized-byte
checking remain excluded. Other transitions retain their existing policy.

## Results

Across 30 regression sources with 73 RUN lines, the supplied main binary
gave 22 SUCCESSFUL, 34 FAILED and 17 UNKNOWN. The worktree gave 29
SUCCESSFUL, 38 FAILED and 6 UNKNOWN. No correct answer was lost. Both
variable-step safe loops went from UNKNOWN to a proof at bound one on
both targets. The repeated-index twin dropped the frame and remained
FAILED. The six UNKNOWN results were unchanged termination cases.
The other differences were already explained by the worktree's
[memory induction change](2026-12-12-memory-induction.md), which added
seven proofs and corrected four erroneous leak proofs.

Follow-up issues: Extend checked frames to descending counters and multiple stores.
