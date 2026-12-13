# Explicit states across calls and nested loops

Issue #1069 extends the search from #1028. On main, two reads in one
iteration and a loop in a callee both left safe examples UNKNOWN. Counting
visits to a block cannot distinguish a changing counter from a cycle.

## Reachability

The single-loop search keeps its compact snapshots and its existing bound
hints. For nested or sequential loops, callee loops, reads in helpers,
multiple reads and recursion, the interpreter explores a graph. Edges end
at branches, input choices, calls and returns. A node includes integer
globals and a stack of instruction positions and register maps. Phi
assignments on an edge are simultaneous. Keeping dead registers can split
a state but cannot merge states with different continuations. Interning
immutable callers shares stack prefixes. Copying them at every block had
exhausted memory in the 200-level recursive prefix regression.

Each read branches independently. Its class belongs to the SSA value, so
a later read cannot replace an earlier interval representative. Partitions
use comparison and switch literals of the same width. Abstract operands
are limited to predicates constant on the class. In particular, comparing
two intervals, computing on one or storing one declines the proof. Boolean
reads enumerate both values. Unflagged integer addition and subtraction
in the full graph use bitvector arithmetic for literal-initialized counters
with constant steps in call-free loops and for direct recursive arguments
outside loops. A callee's global can still accumulate across invocations
even when each invocation takes only two steps. Input-driven additive recurrences
remain with BMC. Enumerating the two callee recurrence controls exhausted
the test runner's memory before this restriction.

A repeated node needs no further expansion for safety. Every successor
will be checked by the original visit. An error or unsupported operation
returns control to BMC. For termination, the loader must first admit the
program for recurrent register analysis. Only an edge to an active DFS
ancestor proves nontermination. A join with a finished branch cannot do so.

## Recursion and limits

Frames also remember invocation arguments and initial globals. Repeating
these for an active function can replay the calls leading to the deeper
invocation because the interpreter admits no access to caller storage.
Decline this case. Treating it as a full-state repeat could miss errors
during unwinding. The finite set of invocation keys bounds accepted stack
depth without choosing a stack size or using host recursion for the graph.

The graph can be very large, including a full counter period. There is no
time or state cutoff. Recursive termination remains subject to the loader's
existing admission rules.

Follow-up issues: compute register liveness at suspension points, extend the termination audit to bounded recursion.
