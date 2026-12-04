# Solve a joined failure one incoming path at a time

In the ReachSafety hardness tasks, Bitwuzla can spend most of its time proving
that a union of incoming paths is incompatible with the union of successful
outcomes. On file-76, checking each of nine incoming paths separately against
the same failed postcondition took about a tenth of a second each. The union
was still running after 80 seconds.

For incremental BMC safety checks, try the separate queries when the guard has
4 to 16 disjuncts and the postcondition is a negated disjunction. A satisfying
model for one path witnesses the original failure. If any answer is unknown,
retry the original query. If all are unsatisfiable, assert their proved
consequence in the same solver instance. A later bound can then reuse it.
On file-76 this reduced the second solve from 25.0 seconds to 0.004 seconds.

Against unpatched main 5408b408, with LLVM 23.1.6, camada 0.27 and a
200 s limit, hardness 100/file-46 and 50/file-76 both timed out. With
only the solver change they returned TRUE in 2.01 s and 1.31 s,
respectively. The #804 array-read change was absent from both binaries.
File-172 still timed out with the solver change. The uthash unlimited-k-steps
guardrail returned VERIFICATION SUCCESSFUL on both builds. The ReachSafety
runs used each task's YAML data model and the unreach-call property.

The shape filter and the 4–16 path bounds are performance heuristics.
The upper bound limits the number of solver calls for easy unions. Across
100 fresh Bitwuzla instances per configuration, an easy UNSAT union took
247 microseconds whole and 330 split at four paths. At sixteen paths it took
348 microseconds whole and 706 split. The timings include the decision and
exclude solver and fixture construction.

The subqueries' temporary assumptions are discharged before recording the
lemma. The asserted consequence is scoped with its premises. Renewing the
solver replays the constraints recorded by Terms and drops the solver-local
lemma. The regression test checks a later violation while the lemma is live,
then drops its premise and verifies that the original claim can fail.
