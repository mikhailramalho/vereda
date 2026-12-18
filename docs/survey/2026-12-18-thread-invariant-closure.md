# Finishing the thread control product

PR #2104 implements the second part of #1968. After integrating main
at 2b5fe2092 the driver selects the invariant fallback using the same
thread-model predicate as the walk. The proof recognizes the linked
mutex initialization model while still declining user-defined pthread
functions. Without that distinction the mutex initialization twin loses
its proof and the synchronization reinitialization test returns UNKNOWN.

A switch with a known selector takes its matching case or the default.
An unknown selector visits every successor, recording equality on each
explicit case before merging facts at its target. Arrivals via different
labels at the same block lose any conflicting facts. The safe switch
worker used to be UNKNOWN through bound three and now proves at bound
one. The other worker still reaches its error on the third iteration.

The previous finiteness argument missed a loop that repeatedly enters
an atomic section without leaving. The analysis now gives up if the
nesting would exceed the number of uses of the begin function. This can
also decline repeatedly calling a helper that leaves a section open.
The unbalanced loop test returns UNKNOWN at the requested bound.

To keep a large control product from crowding out bounded exploration,
the fallback has a work budget of four million copied entries across
enabled steps. Each step counts the thread records, call stack frames,
owners, create sites and value facts it copies. This is a work estimate,
not a memory bound. Exhaustion returns to the bounded walk. Only draining
the worklist constitutes a proof.

Follow-up issues: none
