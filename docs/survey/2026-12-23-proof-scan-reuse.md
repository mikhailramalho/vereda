# Reuse static proof scans

Keep traversal state local to one proof or immutable export. The indirect
call check caches successful subgraphs separately from active recursion.
The loop write check remembers completed reachability queries, including
negative answers only after exhausting the graph. Source invariant export
shares variable lookups and counts checked source locations once.

A relational candidate used to visit the same expression once for every
path to a leaf. Discover leaves in their original order and propagate
coefficients from parents to children in reverse postorder. The new
sharedRelation test doubles a PHI twenty times and subtracts the PHI.
It checks that the resulting coefficient is 1048575 and the other
coefficient is -1. A standalone run including IR parsing on CPUs 20–29
took a median 41.586 ms on 4162b1b3a and 0.398 ms with this change over
three alternating runs. This isolates expression sharing and does not
measure full verification time.

Candidate discovery also shares initial value queries, dominator and
loop information, and per-function write and callee lists across cells.

Follow-up issues: none.
