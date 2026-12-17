# Entry-relative affine claims for written arrays (#1812)

The existing Karr producer handles integer phis and fixed global cells.
A constant prefix supplies another source of candidate coefficients. For
a load at a cursor, propose its contribution with the load's extension,
truncation and sign. The resulting modular linear form over header phis
and fixed stack cells should equal its value at entry. Its coordinates
can include unsigned threshold indicators. An overwrite at j changes
the contribution by the difference between the new and old element
once the cursor passes j. Visiting dominating stores backwards picks
the last known update of each element. Multiple accumulators have
separate forms, including distinct descriptions for deduplication.

This extends #1809's proposal and checking protocol. The analysis uses
fill values as hints only. The walker still executes the original loads,
guards and updates against ordinary memory. Each invocation with one
entry takes a fresh snapshot, checks initiation, assumes the equation at
the arbitrary header and checks all first-iteration back edges with
claimCandidate. Dropping a failed hypothesis rebuilds the step. This
also covers preceding sequential transitions and refined inner transitions.
A fold that would skip those obligations gives way to the ordinary loop
step on such a retry. Local snapshots supply no source-witness facts.

Checked ranges for independent cursors include widened comparisons.
Bounds on enclosing counters let induction discharge a finite outer
loop by exhaustion. The three-round control needs k = 4. Its inner
equation is instantiated again for each outer visit. The two-path
control proves at k = 1 because both real updates preserve one equation.

## Measurements

Release LLVM 23, CPUs 0–9, unreach-call, incremental k-induction with
max-k-step 9. The table gives verdicts on 1ee3c4ce and single-run verifier
seconds on the branch with two concurrent workers. All branch verdicts
were SUCCESSFUL. Worker counts differed between runs, so the comparison
uses verdicts only.

| Task | Main ILP32 | Main LP64 | ILP32 s | LP64 s |
| --- | --- | --- | ---: | ---: |
| s4if | UNKNOWN | UNKNOWN | 1.026 | 1.077 |
| s5if | UNKNOWN | UNKNOWN | 3.146 | 2.815 |
| res2o | UNKNOWN | UNKNOWN | 3.868 | 4.337 |
| zero_sum_const1 | SUCCESSFUL | UNKNOWN | 0.037 | 1.131 |
| draft | UNKNOWN | UNKNOWN | 0.135 | 0.134 |
| later_write | UNKNOWN | UNKNOWN | 0.129 | 0.118 |
| nondet_bound | UNKNOWN | UNKNOWN | 0.126 | 0.121 |
| outer_loop | UNKNOWN | UNKNOWN | 5.889 | 7.817 |
| start_one | UNKNOWN | UNKNOWN | 0.129 | 0.110 |
| two_path | SUCCESSFUL | SUCCESSFUL | 0.178 | 0.183 |

The focused CTest selection covering affine hulls, fills, nested and
sequential induction, prefixes and array folds gave 172 passes and no
failures. Both configurations of the existing FUTURE kinduction_prefix_sum
remained UNKNOWN. Safe and false controls cover overwrites, multiple
accumulators, aliases, holes, different bounds, narrow values and wrap.

The proposal handles constant fills, fixed overwrite offsets and an
entry-relative form at one incoming arrival. General written-region
transfer in Karr, arbitrary guarded joins, parameterized nested summaries
and modular hulls with precise casts remain separate work.

Follow-up issues: #1849, #1850, #1851, #1852.
