# Checking a proposed loop period against the transition

This supersedes the single-site rule in the earlier
[period survey](2026-12-25-exitless-periods.md). Finite and periodic
summaries use the same body audit. The direct call dispatcher supplies
the effects of active assertion and error calls. The proof only sees
the checks and returns of a guarded walk.

## Obligations

Try one period of the widest integer header component. Evaluate all
components at the same visit. Check the entry values, every guarded
backedge against the next visit, and the last backedge against visit
zero. An extra bit holds the exclusive upper bound. For example a sum
of successive counters can acquire the high bit after the counter
repeats. The wrap proof must then fail.

The probe uses private arrivals, bindings, claims and trace, and a
temporary solver scope. Reject hidden cuts, new inputs, writes,
changed memory, or a stopped path with no active violation. The state
must include all loop-carried effects. This version can use ordinary
loads and calls whose effects are proved stable. It defers mutable
memory, fresh inputs and operations whose definedness is uncertain to
ordinary unwinding. Explicit unwind limits and termination keep their
own semantics.

## Competing checks

Compare two arbitrary visits with the same entry state. A different
earlier failure could invalidate a target. For multiple-property runs
only earlier stops prevent reporting a later hit. A conflicting model
suggests absolute and relative visits at which a blocker might occur.
Check the actual blocker at those visits for each input and prove no
conflicts remain. If that proof fails, unwind normally. A model never
chooses the inputs retained for the proof.

## Results

All four examples in #2752 reported FAILED at bound 1 at both widths
in 11–22 ms each. The exitless target has a compact witness. Earlier
finite scalar summaries retain their existing witness limitations.
All 64 small counter runs agreed with exhaustive enumeration, 52 safe
and 12 unsafe. The 76 focused regression runs passed.

Two checks at n+1 and n+2 with symbolic n reported the earlier target,
even when it appeared last in the source. For competing checks at n+1
and 2n+2 the candidate blockers left a conflict. The walk fell back
and reported UNKNOWN at bound 1. Both outcomes held in ordinary and
multiple-property mode. Assertions in a loop with a helper reading a
global input also summarized without any explicit error call.

Follow-up issues: none.
