# InstCombine's dominating-condition scans: no lever outside LLVM

Issue #1321: after #1245's fixes, most of IR loading on N guarded call sites on one
value (`if (c == i) { ret = g(i); if (ret) return ret; }`, all in main) is InstCombine.
This records where that time goes in LLVM 23.1.6 and why Vereda has no exact way to
avoid it.

## Measurements

The probe was compiled as `vereda.py` does and loaded with `--dump-ir-only`, by a
build of main with #1323's changes applied, one core, on a loaded machine (read the
growth, not the seconds). The second column is `opt -passes='function(instcombine<no-verify-fixpoint>)'`
alone on the IR after mem2reg and SROA.

| N      | load (`--dump-ir-only`) | InstCombine alone |
|--------|-------------------------|-------------------|
| 4,000  | 3.1 s, 79 MB            | 3.4 s             |
| 8,000  | 10.0 s, 124 MB          | 15.0 s            |
| 16,000 | 46.8 s, 217 MB          | 67.8 s            |

Both grow four to five times per doubling. At N = 8,000, 80% of the load is
`DominatorTree::dominates(BasicBlockEdge, BasicBlock)` and the three loops that call
it. A call graph from LBR at N = 4,000 splits the calls to `dominates` evenly between
three scans of `DomConditionCache::conditionsFor(c)` per `icmp eq c, i`:
`foldICmpWithDominatingICmp` (inlined into `visitICmpInst`), and, from
`simplifyICmpInst` through `isKnownNonEqual`, both `isKnownNonEqualFromContext` and
`computeKnownBitsFromContext`. InstCombine registers each branch in the cache when it
visits it, in reverse post order, so the compare of the k-th site scans the k - 1
branches on `c` before it, three times. None of them dominates it (each false edge
ends in a block the call's `return` path also reaches), so the scans find nothing.

## Why there is no fix in Vereda

LLVM 23 has no switch for this. `InstCombiner` builds its `SimplifyQuery` with its
`DomConditionCache` unconditionally, `visitCondBrInst` registers every conditional
branch, and `InstCombineOptions` holds only `VerifyFixpoint` and `MaxIterations`
(already 1). The one related option, `-dom-conditions-max-uses`, bounds the use-list
walk of `isKnownNonNullFromDominatingCondition`, not the cache's lists. Reordering the
pass list does not help either: only mem2reg and SROA run before InstCombine, and
neither changes the number of branches on `c`; turning the chain into a switch
(SimplifyCFG) would change the blocks and names the walker and the witness rely on.

The exact fix is in LLVM: have the cache answer which of a value's branches dominate a
block by walking the block's dominators, instead of testing every branch on the value. That is an upstream
change and was not made or reported here.

Follow-up issues: the LLVM-side change described above, if it is wanted (#1321 stays
open for it).
