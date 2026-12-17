# Recovering the finite array comparison in #1660

The remaining array-examples/standard_strcmp_ground task initializes two
arrays of 100000 independent integers, exits on a mismatch, then checks
each pair on the equal path. The first loop writes two cells per iteration.
The single-cell summary cannot replace it. PR #1996 concerns reuse of
existing writer summaries in induction and does not cover that case.

I compared Release builds with Clang 23, ILP32, unreach-call, incremental
BMC and k-induction, a 60 s wall limit and a 6000000 KiB address-space
limit. Some runs overlapped builds or tests. Times are verifier seconds
for completed runs. The host differs from BenchExec.

| Revision | Outcome | Last bound |
|---|---|---:|
| 4efb5fc4b | TRUE 13.568 s | 100001 |
| c61691d26 | TRUE 16.417 s | 100001 |
| 3718f8501 | timeout in step solve | 2047 |
| 47e6c214d | timeout after base | 8191 |
| patched | TRUE 20.897 s, repeat 15.145 s | 100001 |

At c61691d26 the transition audit rejects the writer because its arrays
may hold pointers. Its child 3718f8501 follows the arrays into the callee,
enabling the step. That change is useful for other proofs. Here the step
remains inconclusive while the base can finish by itself. Apply the existing
finite-prefix scheduling rule to unreach-call after a settled inconclusive
step. An untried step still runs, including nonlinear obligations. The
driver reconsiders the order at each bound and keeps the last configured
step. The rule concerns open cuts with known completion bounds, and stops
when a program check remains to solve.

There is a second cost on current main. With induction disabled, 47e6c214d
still timed out while walking bound 65535. The order graph introduced by
#1855 iterated over all path facts each time another comparison changed the
snapshot. The comparison scan repeatedly extends a shared prefix. Use the
fact trie's diff to insert new edges. If an old Boolean premise is removed
or changes polarity, discard the graph and reconstruct it on demand. This
also covers returning to an earlier branch. Other simplification caches
still reset on every change. The final run peaked at 1550 MB.

Focused CTest selection covered induction, array summaries, order facts,
borrow, relational and overflow tests. There were 1531 passes, 30 skips
and no failures. The updated unsigned borrow unit also passed separately.

#1668 and #1717 measured the Cir2c and batchnorm recoveries. This change
addresses the array comparison. The other unresolved groups have their
own tracking issue.

Follow-up issues: #1835.
