# Distinct candidate identities

PR #1565 keys retained walker claims by `(Candidate::id, Loop *)` rather than
list addresses. `comparisonCandidates` changed one local candidate's allowed
range and pushed it for both a predicate and its inverse. Both copies inherited
one id, merging their violations into one check. One of those comparisons fails
at every header visit, so rejecting that shared check could remove the true
comparison first. This loses refinement precision, not soundness.

Assign fresh ids to every proposal when the comparison builder's list is final.
The audit of intervals, differences, recurrences (including distances, remainder
and guarded bounds), path equalities, relational and size proposals found no
other changed candidate reused for multiple pushes. Their constructions are
inside each proposal's loop or callback. List aggregation, suspension/restoration
and the driver's equal-candidate pairing copy the same claims and retain ids;
the normalization copy used for deduplication never becomes a proposal. A debug
assertion checks id uniqueness whenever the walker consumes a candidate list,
including inner bounds after merges. The resumable-walk comment now allows the
same bound after candidate changes, including for unaffected inconclusive steps.

`kinduction_inner_candidate_ids_safe.c` keeps `i < n` at every inner header with
conditional increments. The signed difference cannot wrap because n is restricted
to [2,100] and i stays in [0,n). Main proves it through comparison refinement,
rejecting only the inverse of that bound. The unpatched PR also eventually proves
it, but drops the true comparison and needs relational refinement. The regression
therefore requires success without relational fallback and forbids dropping the
true comparison. It runs with both -m32 and -m64 and the reach-error property.
Run natively under ASan and UBSan with n from 0 through 101, the test raises no
error. The full suite passes, and the regression passes at both target widths on
this branch and on main.
