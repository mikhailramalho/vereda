# #1416 — reaching the last LCR round without advancing Problem12

I recommend a separate allowance for loops with a proven finite upper bound
in incremental reachability checking. Keep the combined program and its
ordinary guarded checks. The first decision is whether to spend the extra
walk before the first solve. This investigation leaves that decision open.

## A control using the existing driver

The [earlier investigation](2026-12-11-combinations-constant-trip.md)
tested a temporary change. Here we can isolate the required depth on the
original combined inputs with no source or verifier changes. In SV-Benchmarks
at `eb5dbd4c217`, use the 25
`combinations/pals_lcr.N.1.ufo.BOUNDED-2N.pals+Problem12_labelLL.yml`
tasks with N from 4 through 8 and LL in 01, 02, 04, 05, 09. Substitute the
decimal value of 2N. The five N=3 matches are outside the stalled set.
All 25 specify ILP32 and false for unreach-call.

Use clang 23 and `vereda.py -m32 --property-file ../properties/unreach-call.prp`
from the combinations directory, with the YAML's C input. Compare these
two controls on both supplied main (`d7e67cdc8`) and this tree (`79346ef2b`).

* `--max-k-step 1 --k-step 2` checks just the first incremental bound.
  This also sets the extra folding budget to zero. Check the ordinary
  unlimited run separately before attributing the cut to open claims.
* `--unwind 1 --unwindsetname main1:0:H` selects a single fixed walk.
  Set H to 2N+1 to include the terminating header test. The rest of the
  program retains bound 1, including Problem12. The dispatcher, assertions,
  unwinding checks and witness path all remain in the program. The driver
  rejects combining the explicit override with `--incremental-bmc`.

On **each binary**, all 25 first-bound runs returned UNKNOWN with a
main1 loop cut. All 25 fixed walks returned FALSE_REACH at
`assert.assertion.1` and the final traced value of i2 was 2N−1 in every
case. No wrong or lost answer across the 50 paired comparisons. This
compares two depth controls on each revision, not two implementations of
incremental scheduling. Witness files were not independently replayed.

| N | H | Final i2 at failure | Extra body rounds per input | Extra node calls | Extra check/assert pairs |
|---|---|---|---|---|---|
| 4 | 9 | 7 | 7 | 28 | 7 |
| 5 | 11 | 9 | 9 | 45 | 9 |
| 6 | 13 | 11 | 11 | 66 | 11 |
| 7 | 15 | 13 | 13 | 91 | 13 |
| 8 | 17 | 15 | 15 | 120 | 15 |

These are source-level walk counts relative to visiting the first round.
Each additional round calls N node functions, transfers N messages and
calls both `check` and `assert`. Across the five labels per row that adds
275 rounds, 1,750 node calls and 550 check and assertion calls per binary.
This counts neither instructions inside callees nor solver terms. Merging
checks by location can hide the extra work in the reported check count.

On both binaries, N=5/01 with H=9 passes the assertion in the explored prefix and
fails only the loop unwinding assertion. The driver prints
`VERIFICATION FAILED` followed by **UNKNOWN**. H=10 already gives
**FALSE_REACH** with two properties left unchecked. H=11 gives the same
real violation with one property left unchecked. A violation can be
conclusive even when another loop is cut. A passing prefix cannot be.

With the ordinary property defaults on main, N=5/01 cut main1 at 1 and
3, then logged “Resuming main” at 7. Even a solo verifier run stopped at
the 100-second external limit before reporting walk completion there.
The worktree reproduced the reported phase as well as the depth. It
cut main1 at 1 and 3, completed the walk at 7 with four checks and 31
symbols, then was still in the Bitwuzla solve at the 75-second external
limit. Neither run returned a verdict. A pending combined query alone
does not identify the expensive disjunct. The earlier study's control
retaining both walks but suppressing only the Problem12 claim reached 11,
whereas Problem12 alone stalled at 7.

Changing just the scratch property's entry to `init(main1())` on main,
keeping the C input intact, gave FALSE_REACH on all five label01 inputs.
Each visited 1, 3, 7 followed by H in the table, with an additional 15
before 17 for N=8. This tests the isolated branch. The fixed-depth
combined runs check that the dispatcher really admits its failure.

## Options and correctness boundaries

1. **Complete the finite loop on its surviving paths.** The earlier
   experiment got 25/25 at k=1 with a constant maximum of at most 64
   backedges. Dropping only the open-claim condition got 0/25. The
   assertion helper calls `reach_error` and then `abort` on failure,
   so even with a constant counter the continuation guard can change.
   Keep that guard and every earlier violation. Allow another ordinary
   iteration independently of both guard equality and the open-claim
   count. Never assume the counter alone implies the next round runs.
2. **Schedule independent alternatives.** The earlier main1-only control
   found 25/25, needing four bounds for N=4–7 and five for N=8.
   `--multi-property` found 0/25 under that study's limit. Splitting a
   query within a bound still leaves the late claim absent. For this
   dispatcher either branch is selectable by a fresh nondeterministic
   integer. One could fork after evaluating it, carrying the exact prefix,
   memory, assumptions, selector guard and trace into each branch. Give
   each its own bound progression and solver so a pending solve cannot
   block the other. A feasible violation suffices. Safety requires
   coverage of both arms, the prefix and any common suffix, with all cuts
   discharged. Separate entry points alone would lose those obligations.
3. **Use explicit local depth where known.** The control above works for
   these inputs today. It requires loop identities and depths from outside
   the verifier and gives no automatic progress on the remaining cuts.
   Raising the global bound also expands Problem12. In the earlier study
   the unbounded walk on N=5/01 reached Problem12 iteration 49 without
   starting the driver solve.

## Design for review

Scope the new permission to incremental unreach-call initially. In
`Walk::loop`, use ScalarEvolution's constant **maximum** backedge count
as permission to walk up to that many backedges, never as an exit proof.
An exact trip count is unnecessary for paths that abort early. Keep the
existing folded case unchanged. Respect explicit bounds, closed loops,
the largest permitted depth and the shared extra-iteration budget.
Preserve eligibility across call suspension and resume. Charge each
extra iteration once. On exhaustion or a still-live backedge use the
ordinary checkpoint and unwinding path, including cuts inside callees.
Do not mark a loop complete merely because an inner cut removed its
last returning path.

The existing `knownBackedges` path runs only without a bound.
`boundedBackedges` rejects calls to defined functions, including the
node routines here. Reusing it unchanged would miss the target. The
earlier 64-backedge allowance and shared 1,024 extra iterations under
unlimited k constrain loop visits but do not bound work inside a call.
For a deterministic work limit, count executed IR instructions across
nested loops and callees during extra rounds, charging overlapping
regions once. Stop granting extensions at the next legal cut, never
discard a partially walked round. This is a soft work limit since one
round can be large. A strict limit would need resumable mid-round state
or a conservative transitive cost bound. No budget outcome proves safety.

Before adoption, pair a last-round error with a safe twin whose intermediate
claims stay symbolic. Check an earlier failing round, symbolic exits,
a cut in a callee, nested budget exhaustion, resume and hard user bounds.
Check the property verdict and trace as well as depth. Audit tests such
as `incremental_bmc` that deliberately keep a loop cut via an open claim
if the policy is extended beyond property-file reachability.

Follow-up issues: #1416 choose the finite-loop allowance and accounting for callee work. #1415 investigate independent progress on blocked claims.
