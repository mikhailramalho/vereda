# Forward analysis schedules and ranking entry facts

Intervals and octagons now use one reverse-postorder plan. A self-loop
or any other retreating edge identifies a widening point. Intervals
compute the plan once per function, reuse it for threshold collection and
keep it across recursive summary retries. This removes a fresh traversal
and header map on every retry. Both clients copy predecessor state and
apply a conditional guard before interpreting PHIs. Two edges from one
branch to the same successor establish no guard.

The clients still decide when to widen and which facts can be joined.

* Intervals keep a stable prefix, revisit calls and headers, collect
  signed thresholds by inlining site and perform two descending passes.
* Octagons retain projections at joins with unreachable predecessors,
  use unsigned thresholds and perform one descending pass. On acyclic
  graphs the descending transfer alone computes the return summary.
* Reachability partitions states by context and can discover new points
  on a return. Its worklist drains in caller and block order and then
  checks every reached point again until none grows. A sweep over just
  the CFG would miss those continuations.
* Affine helper replay accepts a normal-returning body when the same
  ordering pass finds no retreating edge. Hull propagation inside a loop
  uses a FIFO worklist with set membership for pending blocks. Each
  strict join increases rank. The domain applies PHIs per edge and can
  stop as soon as the projected header has full rank.
* A branch restriction can narrow a scalar only when the compared value
  still represents its contents. Intervals use the loads following the
  last possible write. Reachability keeps the current value of each
  tracked cell. Octagons keep their relational transfer.

Ranking's sign analysis and the disjunction of entry ranges now live in
the analysis stage. The walker encodes their results in the pre-state.
No range disjunction means that the analysis declined the proof, while
a completed exploration with no incoming state means an unreachable
header. The existing instructions and exploration limits remain in force.

## Validation

The native scheduling test covers a self-loop, a dead predecessor, two
branch arms with the same destination, a widening pass that needs another
round, and a context appearing during the final closure check.

I compared the first test invocation of 179 interval, octagon, reachability,
nested entry range, moved PHI and ranking fixtures on Linux x86-64 with
LLVM 23. The baseline was ab797da6b, whose verifier, models and tests are
identical to the PR base 47bbd4a0c. All verdicts matched. Each run reported
82 SUCCESSFUL, 82 FAILED and 15 UNKNOWN. The sum of wall times changed from
56.49 s to 57.66 s. Maximum peak memory stayed at 76 MB. These are single
runs under concurrent load, so they give no reliable speed comparison.

Before migrating affine propagation, 3,702 of 3,760 selected CTests
passed and 58 FUTURE tests skipped. The separate affine run passed 112
of 114 tests. Both runs of affine_hull_later_write_safe skipped with
the same UNKNOWN as the baseline. All 56 paired affine verdicts agreed
with the baseline, with summed wall times of 36.96 s and 36.72 s and
peak memory of 87 MB on both builds. The native test also checks that
two strict joins on a self edge trigger one revisit with both facts.

Follow-up issues: none.
