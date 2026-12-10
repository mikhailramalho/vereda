# Checked bounds for conditional counters

The iftelse step admits i=6 and j=UINT_MAX. Both are divisible by three,
but incrementing j loses that residue on wraparound. The entry program's
small bound on i is insufficient without a checked bound on j.

The existing recurrence retry now proposes signed-nonnegative ranges for j
and the wrapping difference i-j. This is limited to an unsigned affine exit
counter with positive stride, a shared nonnegative constant start, and a
conditional counter whose increments lie between zero and that stride.
A nontrivial remainder proposal must already exist. These are bitvector
claims, not mathematical inequalities assumed by the producer: entry and
preservation checks validate each range before it can support a proof.

Default Vereda proves canonical iftelse at bound 1; main remains UNKNOWN
through bound 4. The small regression has the same gain at both target
widths. False assertions remain FAILED, and legitimate high-bit starts omit
the new ranges. Both ranges have independently SAT-refuted obligations on
the wrapping control. Swapped, inverted and inclusive exits are covered.

Validation: 3,716 own tests pass with five existing skips; all 12 active
imported induction tests and eight focused configurations pass. Thirteen
native LP64 controls under UBSan give their expected outcomes without UB
diagnostics. No performance or all-corpus improvement is claimed.

Issue #1212 remains open for vnew2's refined query and scalar-global
remainders. Neither those gaps nor division/backend policy changed.
