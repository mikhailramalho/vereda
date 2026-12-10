# Ranking: reject candidates by the models already found (#1247)

Issue #1247 listed five costs under the termination property, traced in the
code but not measured. Each got a scaled probe, run with
`--property-file termination.prp --unwind 2` on a loaded machine, so read the
growth per doubling, not the seconds.

## Candidate queries

Probe: `while (__VERIFIER_nondet_int())` over a state variable and P int
locals, each changed in one state (`x_i = x_{i+1} * 3 + 1`), all live after
the loop. No linear rank exists, so `walker::ranking` tried every candidate:
4(P+1)^2 calls of `checkSatAssuming` (counted with a gdb breakpoint).

| P  | queries before | time before | queries after | time after |
|----|----------------|-------------|---------------|------------|
| 5  | 144            | 1.10 s      | 6             | 0.04 s     |
| 10 | 484            | 10.6 s      | 5             | 0.04 s     |
| 20 | 1,764          | 89.3 s      | 4             | 0.05 s     |
| 40 | (6,724)        | not run     |               | 0.09 s     |
| 80 | (26,244)       | not run     |               | 0.27 s     |

Before, time grew about 8 times per doubling of P: four times the queries,
each about twice as slow, and peak memory went from 79 MB to 374 MB. A
satisfiable query's model is a transition of the loop on which the candidate
does not decrease. `ranking` now keeps the model's values of every header phi
before and after the iteration, and evaluates each later candidate on the
kept transitions first: one on which it does not decrease is a model of that
candidate's query too, so the solver is not asked. A candidate is still
accepted only by an unsatisfiable query, and the candidate order is the same,
so the answer is the same. The issue's other idea, skipping pairs with a phi
whose `pre` and `post` are one term, needs no code: on every kept transition
such a pair moves exactly as its other phi alone, which that transition
already refuted.

A loop with a rank gains too: `ranking_refuted_candidates_safe.c` (rank
`y - x`, four other locals) went from 119 queries to 6.

## Setup per `ranking` call

Probe: M sequential loops in one function. With a body outside the total
integer subset (`s = s / 3 + i`), `ranking` built the dominator tree and
LoopInfo of the whole function before rejecting the loop. Building them after
the rejection:

| M     | before | after  |
|-------|--------|--------|
| 500   | 0.76 s | 0.65 s |
| 1,000 | 1.85 s | 1.33 s |
| 2,000 | 4.95 s | 2.81 s |

Growth per doubling went from about 2.6 to 2.1 times.

With a total body (`s = s * 3 + i`) the loop is not rejected, and each call
costs the whole function: 1.5 s, 4.3 s, 13.7 s and 48.6 s for M = 250, 500,
1,000 and 2,000 (3.3 times per doubling), of which the walk and the solver
take 2 s at M = 2,000. The profile shows `scalarIteration`'s fresh symbol for
every integer instruction outside the loop (about a quarter), the dominator
tree, LoopInfo and SCEV built once in `ranking` and once more in the `Walk`,
and a new solver per loop. This is not changed here. Binding only the values
the loop's operands reach would be the small change, but the transition also
reads values no loop instruction names (SCEV start values and bounds), and an
unbound read throws `Unsupported`, which would lose a proof. The exact fix
has the encoder bind an outside integer on first read, and passes the
prover's dominator tree and LoopInfo through `proveLoop` to `ranking` and the
`Walk`.

## Inlining and strings per call

Probe: N call sites of one loop-free integer helper before a loop SCEV cannot
bound. Time was 0.12 s, 0.24 s, 0.52 s and 1.30 s for N = 1,000 to 8,000:
linear to 2.5 times per doubling. `totalIntegerSSA`, `Prover::call` and the
demangler are below 1% of the profile; `CloneModule` and the value mapper
take a few percent. What does show at N = 8,000 is IR preparation (0.66 s of
1.4 s): `ir::writtenBeforeRead` and `DominatorTree::dominates` hold 39% of
the samples. Nothing changed for these items.

Probe: a helper chain of depth d with fan-out 2 called in a loop. Time was
0.04 s, 0.12 s, 0.50 s and 2.16 s, and memory 46 MB to 399 MB, for d = 8, 10,
12 and 14: twice per level, all of it in `InlineFunction` on the proof copy
(the walk takes 0.14 s at d = 14). Only a size limit would stop it, and a
limit can change a verdict where the inlined body gives SCEV the bound, so
none was added.

## Verdicts

Every test that runs with the termination property or matches
`termination|ranking|terminat` (394 files, 612 runs, 100 s each) gave the
same result with the binary before and after: 207 SUCCESSFUL, 200 FAILED, 55
UNKNOWN, and 150 without a verdict in both (skipped, timed out or an error
exit).

Follow-up issues: `ranking` on a total loop costs the whole function per
loop (bind outside inputs on first read; share the prover's dominator tree
and LoopInfo with `ranking` and the `Walk`; one solver for all loops of a
function). `ir::writtenBeforeRead` with `DominatorTree::dominates` is 39% of
a run with 8,000 call statements updating one local. The termination proof
copy inlines a fan-out-2 helper chain into 2^d instructions; a limit needs a
check that no SCEV bound is lost. `ranking_refuted_candidates_false.c` stays
UNKNOWN: the walk does not report the repeated state of a `continue` branch
as non-termination.
