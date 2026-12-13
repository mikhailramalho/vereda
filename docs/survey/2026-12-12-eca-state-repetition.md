# State repetition for reactive safety

Issue #621 predates two relevant changes. Vereda now has k-induction with checked header candidates and an exhaustive concrete prepass for finite-input loops. The prepass can already close a reachable set under every input class. It declines unsupported operations and leaves failure validation to BMC. This change supplies two missing induction techniques. Disable the prepass with `--explicit-state-search=false` to measure them separately.

## Constant assignments

The ordinary interval join forgets holes. The safe regression starts at 1, writes 4 or 7 and has a transition from 6 to 5. A later visit to 5 fails. Main proposes [1,8), so an arbitrary induction start can stay at 6 as long as necessary and then take that transition. The scan includes even the syntactically present write of 5. Excluding 6 suffices because the step assumes earlier visits did not fail.

For a nonescaping integer cell with simple whole-object accesses, collect its initializer and the values stored throughout the module, including in helpers. Traverse phi and select alternatives with a visited set to handle cycles. A load of the same cell can retain an earlier choice. A promoted header phi uses its incoming values as roots. Any other source, including arithmetic, stops this proposal. Sort the literals at their original bit width and coalesce adjacent values into ranges. Keep the interval and add the disjunction when it contributes a restriction.

The scanner proposes a claim. Entry and preservation obligations still validate that claim, including the effects of calls. A syntactic write set can contain unreachable values and omit unknown effects. No assertion or path is removed on the authority of this scan.

## Simple paths

With `--k-induction --simple-path` for unreach-call, use the walker's recurrent-state audit on a single entry-function loop. It checks reachable instructions and direct callees for integer operations, fixed global addresses and supported calls. Outside this fragment ordinary induction continues. Each snapshot contains every header phi and each global byte written in the loop or a callee. Other live-ins and other bytes remain fixed between visits. Each fresh input is independent. The checkpoint saves the frame and its history before the last iteration so resuming does not compare a visit with itself.

If a shortest failing execution contains two equal header states, replay the suffix of the second visit from the first, including its input choices. This yields a shorter failing execution. Thus any shortest failure beyond the checked base has a suffix of k safe iterations followed by a failing one with all k+1 header states distinct. The step excludes equal pairs under their visit guards. The base is unrestricted and candidate preservation precedes the exclusion. A single repeating execution alone says nothing about safety of the other input choices. This argument does not require termination or fairness.

Pairwise comparisons cost quadratic space in the number of visits. The switch is opt-in and has no automatic time or depth trigger. The two-cycle regression needs a comparison with a nonadjacent state. Its twin can fail on the third visit, so omitting the callee's writes or comparing a replay with itself risks a premature proof.

## Results

At both pointer widths the constant-domain example changes from UNKNOWN through bound 2 on main d7e67cdc to SUCCESSFUL at 1. The cycle example changes from UNKNOWN through 3 to SUCCESSFUL at 2 with the new switch. Both twins still fail at 2 and 3 respectively. The finite native ASan and UBSan runs agree.

The local sample takes the lexically first two TRUE and first FALSE unreach-call YAML tasks per problem from 01 through 09, ILP32, with k-induction through 2. Main and the worktree each proved the six TRUE tasks from 01, 02 and 04 with explicit search disabled. No other task yielded a definite verdict in that configuration. Ordinary intervals already capture many of the consecutive ECA cell domains. For example, Problem01_label00 already had a16 in [4,7). The new disjunction on its return-value phi did not change the verdict.

The initial induction comparisons had a 30-second external limit. Main had 5 proofs, 3 UNKNOWN and 19 interrupted runs. Standalone retries with a 10-second limit recovered Problem04_label01. The worktree had 4 proofs, 2 UNKNOWN and 21 interrupted runs after repeating runs affected by temporary file cleanup. Individual retries of the two missing Problem04 proofs with a 120-second limit recovered both. A separate simple-path attempt on the 12 remaining TRUE tasks reached the 15-second external limit on each. These are censored observations on a shared machine. They establish neither the fraction of all 362 tasks provable by induction nor an advantage on this sample.

Restoring the default explicit search on the 12 sampled tasks in Problems 01–04 gave identical results with both binaries under a 20-second limit. All eight TRUE tasks were proved by exhaustion, with 29, 18, 31 and 169 states per problem respectively. Two FALSE tasks returned UNKNOWN at the shallow cap and two reached the external limit. No definite verdict was wrong or lost. Arithmetic updates in Problems 10–19 remain outside the constant-assignment experiment.

Follow-up issues: measure induction and simple-path coverage on all constant-only ECA tasks on the benchmark box, and investigate relational invariants for arithmetic updates in Problems 10–19.
