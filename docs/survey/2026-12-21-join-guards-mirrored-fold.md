# A mirrored guard fold dropped a leak-graph edge

`memsafety-ext/skiplist_3lvl.i` (valid-memsafety, expected TRUE, ILP32) answered
FALSE_MEMTRACK with `--k-induction` from #2284 on. Earlier builds timed out at
300 s, and with `--unwind 3` they answered TRUE where #2284 answered FALSE, so
the wrong answer did not merely become reachable once the run got faster.

The counterexample is a leak at the return of `sl_random_insert` on its third
call. With the choices it picks (first node at level 1 only, second node at all
three levels after the first, third node at levels 1 and 2 after the second),
the head keeps `n1` pointing at the first node, and the first node is reachable
from the list through that pointer alone. Native runs agree: the program built
with clang's AddressSanitizer and LeakSanitizer, driving `__VERIFIER_nondet_int`
from every 16-bit choice sequence (65,536 runs, the counterexample's among them),
never leaked and never tripped a sanitizer. The label is right.

Naming each leak-graph term as a fresh Boolean in the dumped formula and asking
Bitwuzla for the model showed the head -> first node edge false although both
of its contributions were true: one from the head's flushed byte array (its
dominant `n1` provenance) and one from its pointer-indexed stores. #2284 merges
these per object, so `Memory::pointers` joins them with `Terms::joinGuards` in
the order `p`, `x or (p and z)`. `Terms::disjoin` then calls `foldOrChain` with
the roles mirrored, passing its `lhs` as `other` by reference. The rule
`(x or (p and z)) or p` is `x or p` set `lhs = x` first, which changed `other`
to `x`, then `rhs = other`, so the join returned `x` and lost `p`. The fold came
with #2257; #2284 only built the first join that reached it in that order.

`other` is now a copy. `tests/ite_chain_eq.cpp` checks that join in both orders
against the solver, and `tests/vereda/skiplist_join_guards_safe.c` reproduces
the false leak (three insertions, `--unwind 3`), with
`skiplist_join_guards_false.c` keeping a real leak found. The task itself now
times out at 300 s again, as before #2284, instead of giving the wrong answer.

Follow-up issues: none
