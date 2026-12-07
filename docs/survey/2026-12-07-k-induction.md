# k-induction, first step (#34)

With `--k-induction`, each incremental-BMC bound k whose base case is
inconclusive (only unwinding checks fail) is followed by an inductive step
on a separate solver. `Walk::induct` havocs the loop state with
`anyIteration`, walks k assumed iterations and then one checked iteration.
In an assumed iteration every safety check, including those on the exit
paths through the rest of `main`, becomes a hypothesis: its negation is
conjoined onto that iteration's back edges instead of being queried.
Unwinding and recursion checks are never assumed. The final back edge ends
the step. If the step is unsatisfiable, the run is SUCCESSFUL; a satisfiable
step only asks for a larger bound and never gives FALSE.

Soundness: take a shortest real counterexample, violating in iteration m.
If m ≤ k the base case finds it. Otherwise no state in iterations m−k..m−1
has a violating successor, or a shorter counterexample would exist, so those
states satisfy the hypotheses, and the havocked header covers them.

The first version takes unreach-call and the default checks, exactly one
unnested loop in the entry function, loop-free and non-recursive calls, and
the writes `anyIteration` can havoc. Allocas, lifetime intrinsics, byval
arguments, external calls and indirect calls in the loop are refused, and
ordinary BMC then goes on. Witnesses, SMT dumps, explicit bounds and
`--no-unwinding-assertions` cannot be combined with the flag.

## Measurements

Seven ILP32 SV-COMP tasks, bound up to 384, 60 s, two runs per binary in
opposite orders: loops/while_infinite_loop_1 and _3 go from UNKNOWN to TRUE;
while_infinite_loop_4 and count_up_down-2 stay FALSE, count_up_down-1 TRUE.
loop-invariants/const and eq1 go from UNKNOWN in 1 to 5 s to a timeout: the
step is rebuilt at every bound and they need invariants (#35, #36). 155
imported ESBMC k-induction tests are promoted to CORE: six initially and 149
in the review refresh, using the importer's marking functions. The final
585-test prefix-filtered run has 157 passes, 428 expected skips, no failures
and no timeouts; unsupported --k-induction-parallel metadata is unchanged.
Of the 39 imported tests that now give SUCCESSFUL where ESBMC expects
another answer, 35 give it on main without the flag too (they define their
own `reach_error`, which the default checks do not count); the other four
(sum03, github_9854_union_root, github_9786_fnptr_with_target,
multi_property_inductive_sibling_unknown) are safe programs ESBMC cannot
prove.

Follow-ups: reuse the step's walk and solver across bounds, several loops
and loops in callees, nested loops, correctness witnesses.
