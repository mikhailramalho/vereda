# Probe the first open loop cut before the phase disjunction

## What the solver was doing

The uthash no-overflow tasks (`uthash_*_nondet_test{2,4}-*`, expected TRUE)
timed out at bound 3 of `--incremental-bmc --k-induction`, all of it inside
CaDiCaL. With the formula dumped at that bound, every signed-overflow and
shift check has already folded away; the only claims left are three loop
cuts: the insertion loop (bounded by a nondet `bound <= 10000`), the walk
over `altusers` and the deletion loop over `users`. All three are bound
cuts, so they form phase 2 of the decision driver, and the asserted query
path sends their disjunction to a fresh solver.

Solved on its own, the insertion loop's cut is satisfiable in 0.17 s (the
dumped formula, through Boolector). The other two are unsatisfiable, but
only after bit-blasting the heap traversals: 0.8 s and 6.6 s alone, 15 s
together, and the disjunction of all three ran past 60 s in Boolector and in
Bitwuzla. The answer the driver wants is the earliest failing cut, which is
the insertion loop's; nothing about the traversal cuts is used, since under
incremental BMC any open cut only raises the bound.

## Change

`solveAsserted` already probes the earliest claim alone before asserting the
whole phase, but only for program checks on a retained walk solver. The
unwinding phases now probe too, on any solver: the base case of incremental
BMC and k-induction, the inductive step and plain BMC alike. A
satisfiable probe is exactly the claim the binary search over the
disjunction reports (the lowest-index failing group), so the verdict, the
statuses and the bound schedule are unchanged. An unsatisfiable probe proves
the first claim and asserts its negation before the disjunction of the rest,
the same path the program-check probe takes; under a deferred chain order
the existing probe logic (renew, conclusive only on SAT) applies unchanged.
Where the first cut holds, the probe is one extra query on a smaller formula
before the disjunction of the rest. The first version limited the probe to
incremental BMC; a second pass widened it, since the argument above does not
depend on the mode. On ten uthash tasks under the nightly options (no-overflow,
memcleanup, memsafety and unreach-call) the verdicts and bounds matched the
first version within one bound (BER and FNV test2-2 reached 31 instead of 29).
The two IR trackers kept their verdicts, with instruction counts within 0.07%.

## Measurements

`uthash_FNV_nondet_test4-3`, no-overflow, nightly options:

| | bound 3 base solve | bound reached in 60 s |
|---|---|---|
| main | > 60 s (timeout) | 3 |
| this change | 0.007 s | 31 (walk now dominates) |

On the first 29 tasks of the uthash list, the no-overflow tasks reached
bounds 27 to 255 within 60 s instead of stopping at 3; none of them is
solved yet, because the inductive step does not hold for them and their walk
grows with the bound. The memcleanup tasks in that set give the same verdicts as main
(the `test10-1`/`test9-1` FALSE ones are already found by main). The twin
regression tests give the same verdicts and times on both builds.

## Other candidates

- `src/memory`: the byte array is indexed by a 64-bit object/offset pair even
  on 32-bit targets (1022 of the 2081 bit-vector sort annotations in the
  bound-3 FNV formula are 64-bit). Narrowing it to the needed object bits would shrink every
  select/store; exact but not PR-sized.
- `src/solver/solver.cpp` (program-check phase): on a fresh asserted solver
  the assertion claims are still sent as one disjunction. The same probe is
  exact there, but it adds a query to every phase whose first claim holds,
  so it needs a bench run over FALSE and TRUE tasks first.
- `src/encode`: the deletion loop's cut appears to compare `prev + hho`
  against null through an ite chain over every allocation base, although `hho` is a
  same-object pointer difference; folding it to an offset would cut the
  chain, if the walker can see that the stored value came from one object.

Follow-up issues: none
