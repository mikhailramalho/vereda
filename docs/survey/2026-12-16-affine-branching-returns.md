# Affine return values across branching helpers

Acyclic helpers now use one transfer for memory effects and integer results.
Reverse postorder supplies a topological block order; each predecessor applies
successor phis simultaneously before joining the incoming states. At each
normal return the call result is assigned from that return value before its
state joins the other returns. Joining the memory effects first would lose
the relation between a branch's update and its result. Single-block helpers
use the same transfer. Needed scalar calls are included even without tracked
memory cells; unsupported results and cyclic helpers remain conservative.

The shared integer kernel and its Hermite reduction are unchanged. Candidate
validation still checks entry and induction edges.

The new safe/false pair couples a returned increment to a global cell update.
It covers separate returns and a merged return phi, at both pointer widths.
Main gives UNKNOWN for the safe case and FAILED for the false case. The merged
analysis proves the safe variants and retains the counterexamples. Native
address and undefined-behavior sanitizer runs agree: the safe program exits
normally, while the false program reaches the error on the defective branch.
The other branch exits normally in both programs.

The focused affine and invariant-candidate run has 82 cases, zero failures,
and ten existing skips.

Both full-suite shards completed, covering 7,212 cases with 251 existing
skips. Nine native sanitizer harnesses needed a rerun with uncapped native
processes; all nine then passed.

Follow-up issues: none
