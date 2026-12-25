# Reusing UNSAT answers across induction steps

Distinct steps can reach the same solver obligation in different contexts.
On the Intel TDX key configuration safety task the outer headers differed,
as did the number of created symbols. Reusing a whole step would lose its
other obligations. A repeated query, however, can have exactly the same
assertions and assumptions up to consistent renaming.

The Bitwuzla adapter records asserted roots before preprocessing, respecting
push, pop, reset and renew. A deterministic traversal numbers the whole DAG,
including the query assumptions. Numbered references preserve aliases between
assertions and assumptions. Node kinds, operand order, sorts, indices and
literal values are part of the key. Only a full key match can discharge the
query. Variables and unsupported sorts fall back to the ordinary solver.
Only UNSAT is reused, with no model or core requested from the backend.
The existing retry in exact order still applies to deferred chain proofs.

One table lives for a multi-header induction round at a single bound. It
contains byte strings and no references to the step solvers. The traversal
uses temporary space linear in nodes and edges. Unique queries can increase
peak storage during a round. Allocation failure while building or storing
keys discards the table contents. No new limit or scheduling rule applies.

## Measurements

Release build against a28b68f20, incremental BMC and parallel k-induction
through the wrapper on 64-bit Intel TDX tasks. Pairs used the same CPUs on a
shared host. The 95 CPU second measurement limit applied to the process tree.
PSS is the largest sampled process-tree sum in decimal MB. All verdicts agreed.

| Task | CPU seconds | Wall seconds | PSS MB |
| --- | ---: | ---: | ---: |
| tdh_sys_key_config expected safety_requirement_havoc_object | 59.32 → 40.72 | 31.01 → 22.50 | 872 → 782 |
| tdh_sys_key_config unexpected safety_requirement_havoc_object | 3.03 → 5.13 | 1.88 → 3.38 | 273 → 256 |
| tdg_vp_enter invalid_input_gpa cover_entry_havoc_object | 38.54 → 38.79 | 35.93 → 35.59 | 584 → 615 |
| tdh_mng_addcx invalid_state_num_tdcx cover_entry_havoc_object | 11.16 → 11.36 | 9.67 → 10.38 | 288 → 284 |

Reversing the order on the unexpected case gave 3.76 → 3.71 CPU seconds.
Sequential controls for the last three rows took 2.57 → 2.72, 34.70 → 36.19
and 9.40 → 9.89 CPU seconds. The latter two had no hits in instrumented runs.
On the first row the instrumented prototype reused 34 queries and retained
354 KB of key bytes in total. Before and after inspection the solver's
assertion dumps agreed on all 134 checks sampled across both key configuration
cases. A separate experiment with #2708 also retained a benefit on the first
case with only three hits, 34.05 → 17.54 CPU seconds sequentially and
51.56 → 22.94 in parallel.

Follow-up issues: none
