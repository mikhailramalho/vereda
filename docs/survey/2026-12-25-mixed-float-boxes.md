# Leave unresolved integer decisions to the exact query (#2726)

The four traced losses stop before the exact solver gets a query.
The first interval pass finishes, then the branching pass keeps splitting.
The previous base abstraction could prove these claims before that pass.
Restoring the abstraction would put it back in front of the easy exact
queries from #2660.

A split can make both halves look better by narrowing the exponent of a
floating-point expression, even when both inherit an unresolved integer
comparison. The progress measure tracks Boolean decisions and float
exponents. It has no component for integer ranges.

In the first revision, during the existing backward traversal of an open box, check whether a
relevant decision still compares an uncertain integer. In that case require
both halves together to reduce the outstanding work, as in the first pass.
Splits eliminating a half still work. Reconsider the decision in each child.
An input seen directly as the bits of a float shares the float's interval.
Treating those views as independent integer computations lost the proof of
`tanh_w4_r2_case_0_safe` in a trial.

This only changes when to give the query back to the exact solver. No box
is refuted by the new rule. On the mixed regression that version returned open after seven boxes.
The solver still found the counterexample.

## Measurements

I compared the ReachSafety-Floats XML from runs 51662789714 and 51737267461.
I ran the 25 gains on both sides of #2710 before choosing the change.
The builds use LLVM 23, Bitwuzla, the wrapper with the architecture from the
YAML, unreach-call, incremental BMC and k-induction. Each entry is one
measurement on a shared machine, with a limit of 60 CPU seconds per run.

| Gain set | Parent 787680907 | Merge 04fe7b738 | Change on f355d3d0b |
| --- | ---: | ---: | ---: |
| Newly solved at the merge | 0 | 14 | 14 |
| Solved on both builds | 4 | 4 | 4 |
| Timed out on both builds | 0 | 0 | 0 |

The paired runs attribute 14 gains to #2710. Seven nightly gains did not
reproduce locally. The other four already had verdicts before the merge.

| Lost task | Parent CPU s | Merge CPU s | Change CPU s |
| --- | ---: | ---: | ---: |
| hardness_floats_has_floats_file-130 | 0.3 | >60 | 0.4 |
| hardness_operatoramount_amount250_file-51 | 1.6 | >60 | 1.6 |
| float_req_bl_0920a | 0.6 | >60 | 0.6 |
| double_req_bl_0460 | 2.0 | >60 | 1.7 |
| float_req_bl_0970a | 0.6 | >60 | 0.6 |

All five return TRUE. The last case was a suspected loss in #2726.
The change also restores TRUE for `hardness_operatoramount_amount500`
files 51 and 41 at 29.9 and 50.0 CPU seconds. The parent took 27.8 and
41.8 seconds. Both hit the limit after #2710.

The 16 `rek*` cases from #2660 have the same 14 FALSE and one TRUE on
the merge and the change. Only `rekcba_aso.4.M1` stays open on both.
The 193 selected Vereda tests for floating point and related cases passed,
including the randomized comparison against the solver.

The other suspected losses in #2726 still exceed 60 seconds.
Amount500 files 2 and 129 took 58.9 and 53.9 seconds on the parent and
now leave the branching pass in under 0.2 seconds but spend the rest in
the exact query. File 2 also exceeded 90 seconds in a separate measurement.
I repeated file 129 in isolation after two controllers shared its log.
Amount500 files 5 and 19 and amount100 file 128 timed out on all three
builds. The known softmax_9_unsafe loss from #2710 also remains.

## First review and revision

An integer comparison may choose a sign without affecting a float bound.
The initial change stopped the reviewer's polynomial proof after five boxes.
It left the exact solver to prove a bound that intervals can handle.

The revised pass computes the truth regions of live comparisons against
fixed bounds. When all of these integer decisions partition a common input,
each exact cut settles a comparison on both sides. The remaining boundaries
split the intervals they cross. This gives linearly many integer regions
without forming a Cartesian product of independent inputs. If a wrapped
intersection requires widening the pass keeps the aggregate rule.

A trial permitting a decision to stay open on one side lost the proofs
of float_req_bl_0920a and 0970a. Permitting independent integer partitions
lost both wrapper file-72 cases from #2728. Requiring every predicate to
settle at once lost compound bounds on a single input.

The revision proves the reviewer's example in 218 boxes. Seven local
variants also prove, including unsigned, equality and compound bounds.
Both wrapper cases prove TRUE again. Their branching passes stop at
395 boxes in 0.004 seconds each.

All 195 selected tests passed. The revised pass retained all 14 gains
attributed to #2710 and recovered the five fast cases and amount500 file 51.
File 41 hit 60 CPU seconds under load with the same 2,391 branching boxes
and 40,767 induction boxes as before. A separate run proved it in 50.7 CPU
seconds.

## Independent numerical progress

The second review showed that two different integer inputs or a bit test
can choose the same sign as a direct comparison. Partitioning at comparison
boundaries lost these proofs. I removed the partitioning code.

The pass now follows the candidate floating input through the unresolved
values of the parent box. It stops at Boolean decisions. If the input
feeds every open numerical comparison without feeding the open integer
operands, the split can use the ordinary per-child progress rule. The
input range shrinks on both sides, and the existing measure must decrease
in each surviving child. Otherwise the aggregate rule still applies when
integer decisions remain. Neither rule can discard a child on its own.
The dependency test uses the parent traversal, which child evaluation
leaves intact. No extra interval evaluations are needed.

Using only a floating midpoint in a trial lost float_req_bl_0970a and
the wrapper cases. Probing both child midpoints separately needed extra
evaluations. Neither trial is used. The dependency test remains conservative
when independent numerical predicates need different axes.

I measured the ten review variants with incremental BMC and k-induction
at both widths. All 20 proved in 0.15 to 0.19 CPU seconds including the
front end, with a median of 0.17 seconds on both this change and 04fe7b738.
Eight further signed, unsigned, equality and compound guard cases passed at
both widths. The mixed counterexample now reaches an endpoint proposal in
179 boxes and the exact solver confirms FAILED.

All 195 selected tests passed. All 14 gains and the seven recoveries held.
Amount500 files 51 and 41 proved in 24.8 and 45.5 CPU seconds. Both wrapper
file-72 tasks proved in under six CPU seconds with 395 branching boxes each.
The 16 rek controls retained the same 14 FALSE, one TRUE and one timeout.

Follow-up issues: none
