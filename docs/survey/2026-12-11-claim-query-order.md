# A stalled claim and a later reachable violation (#1415)

## Starting point and decision

The starting commit is `883e005622353c999c1c6473d99ccbbc38b82d8e`, identical
to the local `origin/fix/1391-earliest-claim` ref (PR #1460). The worktree
already contained that commit despite the task's description of its creation
from main. No checkout, reset, rebase, stash or commit was needed.

Take the task's survey-only exit. I have not established an exact, cheap
replacement for the blocking query order. This is not a proof that none
exists. In particular, independence is a sound basis for decomposition only
with additional conditions; it is not a way to choose which component will
finish first. No solver or walker behavior is changed, and no claim is
discarded, marked proved without a proof, or reprioritized by a heuristic.

## The measurement behind solver.cpp

`git log --all -S disjunction -- src/solver/solver.cpp` finds
`326fb6954e3547727264bc8669e5de6d51f487a3`, "Optimize solver check dispatch,
witness building, and driver startup (#240)". Its survey is
[`2026-11-25-solver-witness-driver-perf.md`](2026-11-25-solver-witness-driver-perf.md).
These are historical measurements, not measurements of today's binary:

| Workload | Sequential | Disjunction first | Cost |
| --- | --- | --- | --- |
| `esbmc-unix2/23_picosat-846_01`, four checks, first fails | 13.66 s wall, 378 MB | 34.80 s wall, 733 MB | 2.55 times wall, 1.94 times memory |
| `vereda/lib_strtok`, nine safe checks, `--unwind 8` | 5.28 s solve, 105 MB | 7.03 s solve, 158 MB | 1.33 times solve, 1.50 times memory |

The experiment used Bitwuzla with `bv-cnf-scope=permanent`. Combining
otherwise unrelated cones causes all of them to be bit-blasted for the first
query. Sequential UNSAT queries already share permanent definitions. The
commit therefore retained OR batching only for multi-property mode.

Today `decide()` retains this sequential single-property path.
`decideNonIncremental()` already asserts the phase disjunction, then searches
earlier groups after SAT. Its earlier-group queries can also block despite
having found a violation. The inherited `selectViolation` hook selects the
first violated claim *on the model's execution path*; it does not require
proving every earlier claim on other paths. A future change must address
both entry points and retain this distinction.

## Exactness requirements

Write a query as `C and V_i`, with global constraints C and guarded violation
V_i. Any SAT answer to this query witnesses a violation. Proving the bound
safe requires UNSAT for every eligible V_i, or their disjunction. UNKNOWN is
neither a proof nor a counterexample. Unwinding obligations must stay in
their separate, later phase. An obligation unchecked at this bound must not
become a proved loop bound or an invariant candidate proof.

The eight programs dispatch to `main1` or `main2` through one nondeterministic
branch in `main`; they do not call the two functions consecutively. Their
violation guards therefore include the dispatch choice. This is relevant to
both dependency analysis and counterexample reconstruction.

## Options and costs

| Rule | Exact part | Why it does not establish the requested cheap fix |
| --- | --- | --- |
| Scan constant-true violation terms before solving | With satisfiable global constraints, a true violation needs no search for its condition | The target violations are guarded by the symbolic dispatch and main2 arithmetic, not constant true. Satisfiable global constraints and an exact full witness are still required; the existing unwind fast path deliberately avoids constructing that witness |
| Query all open claims with OR | Equivalent to asking whether any claim fails | Reintroduces the measured bit-blast/memory cost; already available in multi-property mode |
| OR only single queries not settled at this bound | Proven UNSAT disjuncts may be removed exactly | Initially every nonconstant group is unsettled. Once the first synchronous query stalls, execution never reaches the rule. Asking the OR before it runs is disjunction-first again |
| Query independent halves separately | Querying each full guarded violation under C preserves its answer | This is still a serial sequence. Whichever component is first may be the hard one. Reversing components fixes this example but can block the opposite example |
| Put FP claims last, or sort by term count, function name, walk depth or source position | Reordering complete exact queries preserves logical answers if they finish | These are hardness predictions, not exact criteria. A small integer multiplication proof may stall before an easy float violation; reversing source order reverses the obstruction |
| Restrict a query to each dispatch arm | SAT in an arm witnesses the original disjunction; all arms UNSAT proves it | A first restricted query can still stall. This is not scheduling progress across arms |
| On solver UNKNOWN, continue to later claims | Safe if unresolved status is retained and any later SAT takes precedence | Does not help a query that does not return. Existing `decide()` stops on UNKNOWN; changing that is a distinct gap, not a solution to the stated stall |
| Run queries concurrently | Complete SAT models remain valid; all UNSAT answers prove safety | Needs independently owned solver state and model transfer/reconstruction, worker cancellation and resource control. Replicates solver/term memory and work; not an existing cheap query-order change |
| Fair scheduling by solver work rather than time | Can retain unresolved obligations and accept only exact results | Needs a resumable solver or deterministic resource budget and a fairness policy. Camada's public check interface exposes wall-clock `setTimeout`, not a deterministic work budget. Repeatedly restarting without retaining search may never progress |
| Abstract the hard cone, then validate/refine | UNSAT of an overapproximation proves the exact OR; an exact validated model proves failure | Spurious SAT requires refinement and exact witness reconstruction. Existing inductive-step FP abstraction does not provide a base-case claim portfolio. This would be a new mechanism |

Independence needs more than distinct source function names or absence of
direct global loads. A sound split must include transitive calls, pointer
arguments and aliases, heap and address-layout state, returned values used
by the caller, assumptions, reachability guards, and shared nondeterministic
inputs. Two functions with no shared memory may still receive the same
caller value. A branch selector alone couples their guarded violations.

At formula level, a sufficient decomposition would partition the symbol
support of all constraints and guarded violations, including arrays and UF
symbols, and close that partition transitively through constraints. Sharing
a symbol conservatively joins components. Removing disconnected constraints
from a query also needs proof that the removed component is satisfiable:
dropping an inconsistent disconnected component can turn UNSAT into SAT.
For a projected SAT model the witness must be extendable to all original
constraints. Keeping all C avoids that soundness problem, but can retain
the expensive unrelated cone.

This infrastructure is not presently a check annotation. `Check` contains
the property, location and violation term, not effect or dependency sets.
`Terms::releaseWalkTables()` releases the internal nodes and symbol tables
on the completed-walk path. `Terms::constraints` records explicit global
constraints, while camada can also assert FP-to-bitvector tie axioms.
The earlier
[`2026-11-26-constraint-slicing-investigation.md`](2026-11-26-constraint-slicing-investigation.md)
documents those implicit constraints and the model-lifetime difficulty; its
837-test study found no disconnected constraints in the 17 slow cases.
That study does not prove splitting these combinations cannot help, but
does rule out treating projection as an already available cheap operation.

Even after sound decomposition, selecting which independent component to
query first remains unresolved. Independence permits solving in either order;
it supplies no theorem about which query is easier. This is why I did not
implement "main2 first" disguised as an independence rule.

## Local validation

No verifier code changed and the vereda suite passes. The eight tasks were
reproduced with this branch's starting binary; the broader before/after sweep
was not run, since no rule was implemented.

Follow-up issues: #1415 stays open. Every exact option found needs a new
mechanism: query workers with their own solver state, a deterministic solver
work budget, or sound constraint decomposition with model extension.
