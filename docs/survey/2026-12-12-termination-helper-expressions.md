# Sharing branch-dependent helper results in termination proofs (#1340)

The dead-result rule from #1314 cannot discard a call on the back edge of
`while (s > 0) s = fd(s);`. The value determines whether the loop continues.
The old proof inlined leaves first. By the time it reached the caller, a
chain with two calls per level had already copied the leaf 2^d times.
The depth-20 regression exhausted the regression runner's 4 GiB address
space on main at both widths.

## Share the result while building the proof copy

Use each loop-free integer helper's SSA body as its result expression.
After a round of inlining finishes a helper, share equal subexpressions
before the next round copies that body. SCEV still reads ordinary IR.
The walker retains all original calls. Drop debug variable records in the
proof helpers before inlining. Otherwise LLVM copies those records at each
level even when their instructions have merged. Keep instruction locations
for diagnostics.

For calls at a and a+1, depth d has only d+1 distinct leaf arguments,
a through a+d. The arguments meet along different paths, so comparing
instructions alone misses matches like (a+1)+k and a+(k+1). Combine
constant offsets with APInt at the operand width, including negative
offsets and zero after wrap. This is modular addition on the weakened
proof copy, where poison flags have already been removed. For the
straight-line XOR chain from #1314 there is one result per level and
offset, a triangular number of nodes in the final expression.

Only audited total integer helpers without assumptions enter this step.
A block-local table retains the first occurrence of each binary operation,
integer cast, comparison or select. LLVM instruction identity checks the
operands, type and operation including comparison predicates. An earlier
instruction in that block dominates each replacement. Calls stay separate,
even when two nondeterministic choices have the same type and no arguments.
A separately chosen value remains a distinct operand throughout the DAG.

Previously a copy with no trusted assumption could be discarded before
SCEV read the exposed recurrence. Allow the same total-integer proof after
forming a helper expression even without an assumption. Keep the original
audit, the memory proof's admission conditions and the original counting
fallback when the additional proof does not succeed.

## Checks

In the safe chain the leaf subtracts one. If the previous level computes
a-1, its result at a+1 is a, even at wraparound. Thus every level computes
a-1 and every positive input descends to zero. The failing twin calls the
chain at s+1 and repeats s. Its smaller depth lets the walker validate the
cycle. The IR tests also distinguish using one choice twice from making
two independent choices and check that the original module stays intact.

At both widths the depth-20 case now gives TRUE by SCEV and the twin
gives FALSE_TERMINATION by a repeated loop-header state. A depth-six
version without an assumption went from UNKNOWN to TRUE. The first RUN
of 51 existing termination tests and two XOR chains at depths four and
eight with a positive-state guard agreed with main on all 53 verdicts
(22 TRUE, 8 FALSE_TERMINATION, 23 UNKNOWN).

Follow-up issues: Share expressions across control-flow joins, handle chains with exponentially many distinct arguments, and summarize calls in the walker when the proof does not settle termination.
