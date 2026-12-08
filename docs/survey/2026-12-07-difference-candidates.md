# Preserved loop-header differences (#1096)

Recorded 2026-12-07.

loop-invariants/eq1.c updates w and x together on one branch and y and z on
the other, so it needs w - x and y - z to stay at their entry values. The
interval producer cannot say that, and SCEV finds no add-recurrence for a
conditional update. `analysis/differences` proposes, for each pair of integer
header phis of one width, the candidate x - y - x0 + y0 in [0,0], with x0 and
y0 the preheader values (two symbolic starts are fine: candidates.h takes
loop-invariant terms). It proposes a pair when, on every back edge, SCEV finds
the incoming difference equal to the header's; merge phis and selects that SCEV
leaves opaque are compared edge by edge or arm by arm. The step checks every
candidate, so the producer need not be sound, and nothing in the walker
changes.

Tests: the producer unit test (matching merge phis, matching selects, symbolic
starts, a mismatched increment rejected); `difference_safe` and
`difference_symbolic_safe` (conditional increments and decrements with
wrapping unsigned arithmetic) and their `_false` partners, which break the
relation on the seventh iteration, at -m32 and -m64. All four ran natively
under ASan and UBSan. The vereda suite and the k-induction subset pass.

Verdicts on the 86 ILP32 loop-invariants and loops tasks (as in the
interval-candidates survey; local, cores 40-49, 60 s, `-m32 --property
unreach-call --k-induction`): PR #1093 gives 37 TRUE, 33 FALSE, 8 UNKNOWN, 8
timeouts; this gives 38, 33, 7, 8. The one change is eq1, proved at bound 1.
No wrong answer.

Not done: inequalities, octagons, relations through unmatched merges, loops
without a preheader.

Follow-up issues: none new; the relational domains the survey on external
tools compares (#1101) cover the rest.
