# Carrying a constant difference across nested loop exits (#1679)

The finite cell producer had excluded entire loop nests after #1669.
In both new safe reductions, the values start at (0, 1) and a guarded
update assigns (2, 3). A zero-trip exit preserves the input pair.
An exit after any number of updates still preserves the difference.
Separate intervals allow (0, 3), so they cannot prove the assertion.

For direct global cells, propose the initial wrapping difference only
when every reachable block storing either cell contains a single literal
store to each and agrees on that difference. Keep the existing scalar,
constant and writer eligibility limits. Compute the differences once per
pair. For scalar replacement, follow two phis together along matching
predecessor edges, including exit phis. Visit each pair once to terminate
on cycles. Require at least one constant pair and agreement among all
leaves. The analysis declines mismatched joins and nonliteral leaves.

Emit a single orientation at each eligible nested header. Blocks can
contain calls between stores. The proposal alone therefore establishes
nothing about intermediate states. The consumer still checks initiation
and preservation, including inner transition refinement, before accepting
a proof. Flat loops retain their existing templates.

## Results

Compared a Release build of 1ae21e21d with this change on CPUs 20–29.
The new tests use k-induction to bound 5. Times are the verifier's total
seconds in one run per target on a shared host.

| Reduction | ILP32 main → change | LP64 main → change |
|---|---|---|
| Inner loop in callee | UNKNOWN 0.249 → SUCCESSFUL 0.067 | UNKNOWN 0.351 → SUCCESSFUL 0.064 |
| Paired phis | UNKNOWN 1.044 → SUCCESSFUL 0.061 | UNKNOWN 1.321 → SUCCESSFUL 0.125 |
| One-sided write after return | FAILED 0.012 → FAILED 0.012 | FAILED 0.012 → FAILED 0.012 |

For combinations, used ILP32, unreach-call, incremental BMC and k-induction
with a 60 second limit and four concurrent runs per build. Times below
include compilation. The change was measured before a readability cleanup
of the literal-store test. Every run returned the expected FALSE_REACH.

| Task | Main wall seconds | Change wall seconds |
|---|---:|---:|
| Problem05_label42+token_ring.04.cil-2 | 28.84 | 28.63 |
| Problem05_label45+token_ring.04.cil-2 | 29.93 | 29.43 |
| Problem05_label49+token_ring.04.cil-2 | 29.53 | 28.13 |
| pc_sfifo_3.cil+token_ring.07.cil-2 | 0.90 | 0.90 |

On labels 42 and 49, #1696 already discards both surviving differences
between a15 and a25 on the original transition before rebuilding the
step. On label 45 the ECA step holds and the other step blocks. Its
retry takes 0.043 seconds of solving on both builds. All three reach
the bound-3 base without rechecking the expensive ECA scalar obligations.

An experiment omitted flat pairs when each coordinate could be assigned
all its literal values independently in separate blocks. This reduced
prefix checks from 179 to 12 on these combinations. It also ignored the
guards that can correlate such assignments. Since the original transition
already prevents the reported repeat solve, the heuristic was discarded.

The ten minepump controls from the #1669 survey all remained SUCCESSFUL
on both builds with the same ILP32 settings. These were run sequentially.

Follow-up issues: #1723 (unbounded, escaped and aggregate cells), #1724
(later ECA bounds), #1850 (parameterized nested summaries), #1851
(guarded relations across overwrites).
