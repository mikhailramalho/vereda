# Preserve counterexamples before refusing wait-loop coverage

The admission-first query introduced by the previous rework hid bounded bugs.
The data and broadcast false twins returned UNKNOWN even though both have a
real counterexample at bound one. A wait-loop cut only omits executions after
the backedge. Every program violation reachable in the retained prefix remains
real, so refusing coverage before searching that prefix was the wrong order.

Remove the driver pre-query and reuse the regular solver's existing phases:
program checks first, admission obligations second, ordinary bound cuts last.
An unbounded condition-wait cut remains an admission obligation, so after no
program violation is found a reachable cut yields the explicit invariant reason
and stops. An unreachable cut allows proof. Finite wait loops keep their ordinary
bound cuts. Other loop and recursion cuts continue to deepen. This also applies
to explicit bounds and nonincremental walking. The now-unused wait-cut tag is
removed; the admission versus bound-cut distinction already expresses the rule.

The regression runner checks all six review twins in default mode, at explicit
bound one and in nonincremental mode. It requires bounded FAILED for each false
twin, explicit UNKNOWN for each safe twin, and no bound growth in any case.
The five synchronization-dependent rewritten false tests remain intact.
No fairness assumption, wakeup limit or time-based verdict switch is added.

| Test (common POSIX prefix omitted) | Admission-first rework | Safety-first correction |
| --- | --- | --- |
| review_cond_data_false | UNKNOWN | FAILED |
| review_bcast_false | UNKNOWN | FAILED |
| review_cond_if_false | FAILED | FAILED |
| review_cond_data_safe | UNKNOWN | UNKNOWN, explicit invariant reason |
| review_bcast_safe | UNKNOWN | UNKNOWN, explicit invariant reason |
| review_cond_if_safe | UNKNOWN | UNKNOWN, explicit invariant reason |
| cond_finite_safe | SUCCESSFUL | SUCCESSFUL |
| cond_unreachable_safe | SUCCESSFUL | SUCCESSFUL |
| cond_helper_unknown | UNKNOWN | UNKNOWN, explicit invariant reason |
| sem_try_false, blocked_false, barrier_blocked_false | FAILED | FAILED |
| cond_timed_false, spurious_false | FAILED | FAILED |

The focused POSIX tests pass, and ASan/UBSan native replay agrees with every
safe and false C source. The full Vereda suite passes.

Checking for violations first costs time on safe programs that reach a wait
cut: the broadcast safe twin takes about 90 seconds to answer UNKNOWN, against
under a second when the cut refused at once. Every wait-cut case still ends at
the first bound. Proving unbounded wait loops needs a loop invariant and is not
attempted here.

Follow-up issues: none
