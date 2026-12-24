# Keep projections hidden by a claim that fails

`loop-new/count_by_nondet` took 0.2 seconds until post-loop comparisons
became candidates (#2542), and then timed out at 60 seconds. Its loop
adds a value from 1 to 999,999 to i and one to k until i reaches
1,000,000, and asserts k <= 1,000,000 afterwards.

The retry after an inconclusive step queues lazy candidates first and
then selects octagon projections. A projection is left out when a known
claim implies it, or when a queued claim already excludes the sampled
step model. The queued claim k <= 1,000,000 excludes that model, so the
retry skipped 0 <= k <= 1,000,000 and i - k >= 0. The queued claim is
not inductive alone and was dropped. The projections had been discarded
by then, so induction had nothing left to add at any bound. The survey
note on [octagon selection](2026-12-13-octagon-selection.md) had
recorded this cost: a skipped helper may cost a proof if another
candidate fails induction.

The driver now keeps the projections it leaves out. After each
inconclusive step it asks the same selection question about the claims
that remain. If nothing was dropped the answer is the same and nothing
is added. If the claim that hid a projection is gone, the projection
joins the step's candidates and is taken off the kept list, so each one
is proposed at most once and the retries end. The first selection
also compares only with claims the step still holds.

A released projection goes through the same path as the other lazy
candidates: the step walks afresh with its entry and preservation
checks, and drops it if either fails. No claim is assumed unchecked.

The other lazy producers do not select against each other. Post-loop
comparisons, cell comparisons, expression recurrences and pointer sets
are appended, and only identical claims are merged. An affine equality
is left out only when the same equality is already known. The skipped
claims were all octagon projections, and all pass through this one
selection.

Both versions ran with incremental BMC and k-induction, 60 seconds per
task, on every unreach-call task of these directories. No verdict was
wrong in either.

| Directory | Tasks | Solved before | Solved after | Time before | Time after |
|---|---:|---:|---:|---:|---:|
| loop-new | 11 | 4 | 5 | 421.6 s | 362.4 s |
| loops | 63 | 59 | 59 | 297.2 s | 294.0 s |
| loop-acceleration | 43 | 40 | 40 | 201.2 s | 199.3 s |
| loop-invariants | 10 | 9 | 9 | 81.3 s | 78.9 s |
| loop-lit | 32 | 27 | 27 | 316.7 s | 315.5 s |
| loop-zilu | 27 | 26 | 26 | 73.0 s | 73.2 s |
| nla-digbench | 29 | 3 | 3 | 1568.5 s | 1569.2 s |
| Total | 215 | 168 | 169 | 2959.4 s | 2892.4 s |

The gain is `count_by_nondet`, TRUE in 0.5 seconds. No other verdict
changed. A further 122 tasks, from the other loop directories and those
the post-loop candidate notes name, gave 99 correct verdicts before and
after, the same ones, in 1685.5 and 1696.5 seconds. `divmul_diverge`,
the target of #2542, stays TRUE at 2.2 seconds. Three tasks of the 337
had a projection released.

The safe test `kinduction_hidden_projection` is UNKNOWN without the
change and SUCCESSFUL with it, for both data models. Its false twin
fails in both. Clang's address and undefined behaviour sanitizers find
nothing in the safe program, and reach the error in the twin with every
input 999,999.

Follow-up issues: none
