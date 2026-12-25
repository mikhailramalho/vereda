# Backward Boolean invariant proposals

A failed induction step can start in a register combination that no
execution reaches. The entry ranges of h_Vending leave such combinations
open. The intermediate states leading to an error also have to be
excluded, since excluding the error alone fails preservation.

## Proposal

After an inconclusive depth-one reachability step, use its recorded
arbitrary header, violation predicate and guarded back edge. Give the
integer PHIs consecutive bit variables in header order. The existing
unsigned range proposals suggest which high bits to set to zero in this
calculation. Treat all other scalar inputs as fresh on every transition.
The proposal currently requires one input and one output visit.

Use reduced ordered binary decision diagrams with state bits before the
fresh input bits. Start with the states that admit a violating input.
For each predecessor expansion, compose the set with all successor
expressions, intersect it with the back-edge guard and existentially
eliminate the fresh inputs. This order preserves correlations between
register updates. Every nonconstant subgraph below the state variables
has some satisfying assignment. Canonical nodes make equality at the
fixed point a comparison of two indices.

The diagram tables and word encodings charge retained indices to the
existing finite-closure space allowance. Unsupported operations and
space exhaustion abandon the proposal. There is no fixed expansion
count. Only nodes reachable from the complement of the final set become
a detached expression, with one bit test per distinct variable.

## Checking

The diagram is a proposal. It can lose information about inputs or use
range candidates that are later rejected. The ordinary full-width step
rebinds the expression on each visit and checks initiation, preservation
and the property. The reachable base case must also pass. The odd
initial parity regression rejects the proposed even parity at entry,
then finds a counterexample at the next bound. As with other detached
expressions, source witness export omits the diagram. The h_Vending
witness contains the supported register ranges alone.

## Measurements

Compared Release builds on main 1b2a7ea39 with Clang 23.1.6 and
sv-benchmarks eb5dbd4c217. Ran unmodified hardware inputs with
unreach-call, incremental BMC and k-induction at maximum bound one.
Times include generation and all proof checks.

For both h_Vending translations, the live diagram had 133 decisions.
The compiler puts a mask on every input in eagerMod. The simpler
prototype without range proposals exhausted the closure allowance there.
Both encodings now prove at k=1. The table reports seconds from launching
the frontend through exit, with one paired run per column.

| Input | Main ILP32 / LP64 | Backward ILP32 / LP64 | Verdict change |
| --- | --- | --- | --- |
| lazyMod.h_Vending | 0.99 / 0.78 | 1.13 / 1.47 | UNKNOWN to TRUE |
| eagerMod.h_Vending | 1.30 / 1.25 | 1.54 / 1.39 | UNKNOWN to TRUE |
| lazyMod.diagonal | 0.21 / 0.24 | 0.27 / 0.25 | TRUE on both |
| lazyMod.client_server | 0.28 / 0.25 | 0.27 / 0.26 | TRUE on both |
| lazyMod.Heap | 1.45 / 2.01 | 1.70 / 2.50 | UNKNOWN on both |

Heap exhausted the diagram budget. The three unsafe lazyMod controls
anderson.3.prop1-back-serstep, collision.2.prop1-back-serstep and
arbitrated_top_n5_w8_d16_e0 retained counterexamples at k=5, 7 and 19 on
both architectures with the wrapper schedule.

The LP64 sample from the affine experiment uses every 26th sorted
lazyMod C file starting with the first. Six workers and a 30 s external
limit gave nine proofs, 34 UNKNOWN results and four paired timeouts on
both versions. Total wall time across completed pairs was 143.7 s on
main and 148.8 s with backward proposals. Median paired ratio was 1.066.
Three paired repeats of the largest absolute increases gave median
verifier times of 10.15 to 8.18 s for pgm_protocol.6, 8.24 to 7.22 s
for pgm_protocol.2, 6.58 to 7.88 s for lifts.3, and 1.32 to 1.21 s
for Heap. The shared machine also ran regression tests, so these numbers
include load variation. A failed diagram attempt adds work even if the
ordinary induction result is unchanged.

Follow-up issues: none.
