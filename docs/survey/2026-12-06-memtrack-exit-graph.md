# One memtrack graph over all exit paths (#963)

Under valid-memtrack, each path that ends the program (main's return, an `exit` call) built
its own reachability graph, with a fresh reach and rank variable per heap object and two
fixpoint equations each. On uthash OAT and JEN test7 the number of exit paths grows with the
bound and each sees one more object, so the variables summed to (k^2+3k+6)/2.

Each exit path now records its live, root and edge predicates at once, from its own memory
and roots, ANDed with its guard, into one graph keyed by heap object. After the walk one
least fixpoint is built over that graph and each leak claim gets its guard and the shared
leak condition. In a concrete run at most one exit path is taken, so every other path's
predicates are false and the merged graph is that path's graph: no leak is lost or invented.
Paths whose roots cannot be recovered still suppress their check and add nothing. The
equations are part of the leak query rather than permanent solver constraints, so the query
of the next bound replaces them. Loop transitions and summarised iterations keep the
immediate check. Deleting the earlier paths' graphs instead was unsound: a program that
drops its last root on a later exit hid the leak.

Measured on the main machine (not the box), baseline 8aadd2f8, -m32, step 2:

| Task | k | Reach/rank B/M | SMT bytes B/M | Solve s B/M |
|---|---:|---:|---:|---:|
| OAT7 | 61 | 1,955 / 62 | 1,604,335 / 559,300 | 0.554 / 0.645 |
| OAT7 | 105 | 5,673 / 106 | 4,794,040 / 1,513,336 | 3.364 / 1.638 |
| JEN7 | 115 | 6,788 / 116 | 5,782,944 / 1,816,471 | 5.927 / 2.115 |

Summed solve time over all bounds went from 66 to 47-52 s (OAT7) and 77 to 59-69 s (JEN7);
some small bounds are slightly slower. The guarded predicates still carry each path's state,
so formula bytes still grow roughly with k^2. Verdicts are unchanged (both UNKNOWN at these
bounds); four new tests cover a safe program, the lost-root program, and leaks visible only
at the first or last exit.
