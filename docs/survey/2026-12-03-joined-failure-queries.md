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

With camada 0.27 and a 200-second limit, hardness 100/file-46 took 1.81 seconds
against 192.11 on d0b63c3e, and 50/file-76 took 1.31 seconds against a timeout.
Both returned TRUE. File-172 took 9.12 seconds. The uthash unlimited-k-steps
guardrail reported 40 passed properties in 115.73 seconds. The benchmark
used the task YAML data models and unreach-call property for the 17 ReachSafety
cases, and the driver's defaults for uthash.
