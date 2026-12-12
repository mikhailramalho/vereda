# Bucketing header-phi difference candidates and sparse path-equality rows (#1318)

Recorded 2026-12-11.

Issue #1318 tracks two quadratic costs on wide loops identified in
`2026-12-09-kinduction-analysis-costs.md`:

1. `differenceCandidates()` in `src/analysis/differences.cpp` tested every
   same-width pair of integer header phis through `preserved()` and
   `ScalarEvolution::getMinusSCEV`: 0.27 s at 400 phis, 1.06 s at 800, and
   4.78 s at 1600 on distinct conditional updates (and 11 to 22 s at 1600 phis
   on AddRec or shared conditional updates).
2. `pathEqualityCandidates()` in `src/analysis/path_equalities.cpp` represented
   each per-path affine expression as a dense `std::vector<APInt>` of length
   `phis.size()`, scanning `phis` linearly on every leaf and comparing all
   `phis.size()` entries for every counter on every path: 0.21 s at 100
   counters, 0.62 s at 200, and 2.02 s at 400 with 9 branches (512 paths).

Both are fixed here while preserving the exact candidate list (same candidates
in the same order).

## Difference candidates: delta-tree bucketing and class representatives

### Exact-equivalence proof

For a loop `L` with backedges $B_0, \dots, B_{m-1}$ and same-width integer
header phis $a, b$ with $s_a = \text{se.getSCEV}(a)$ and
$s_b = \text{se.getSCEV}(b)$, `preserved(va, vb, diff)` succeeds on a pair of
backedge values `(va, vb)` either by the SCEV base case
`se.getMinusSCEV(ta, tb) == se.getMinusSCEV(sa, sb)` or by recursing through
matching non-header `PHINode`s in the same block inside `L` or matching
`SelectInst`s with the same condition.

1. **SCEV leaf identity.** `ScalarEvolution::getMinusSCEV(X, Y)` calls
   `getAddExpr(X, getNegativeSCEV(Y), SCEV::FlagAnyWrap)`. Under `FlagAnyWrap`,
   `getAddExpr` performs canonical abelian-group arithmetic in
   $\mathbb{Z}/2^w\mathbb{Z}$ (flattening `SCEVAddExpr`, combining constant
   multiples of equal atoms, adding same-loop `SCEVAddRecExpr`s componentwise,
   and lifting loop-invariant terms into an `AddRec` start). Thus
   $t_a - t_b = s_a - s_b \iff t_a - s_a = t_b - s_b$. Defining
   $\delta(a, v) = \text{se.getMinusSCEV}(\text{se.getSCEV}(v), s_a)$, any pair
   matching at the SCEV base case has $\delta(a, v_a) = \delta(b, v_b)$.

2. **Structural recursion and collapsing.** For each phi $a$, we build an
   interned delta-tree signature `sig(a, v)` over backedge values:
   - Non-expandable values become `Leaf(delta(a, v))`.
   - A nested-loop `PHINode` whose SCEV is a `SCEVAddRecExpr` becomes
     `Leaf(delta(a, v))`: if such a phi does not match at the SCEV base case,
     recursing onto its inner backedge cannot match either (the inner step
     either cancels, contradicting the failed base case, or leaves a non-zero
     inner step that cannot equal the loop-invariant outer difference).
   - Cyclic `PHINode`s or `SelectInst`s hit `visiting` and become
     `Leaf(delta(a, v))` (matching `preserved`'s `active` cycle check, which
     only allows a cycle to succeed at the base case).
   - Non-header merge `PHINode`s inside `L` sort their incoming edges by
     `BasicBlock *` (so incoming-edge ordering does not matter), compute child
     signatures, and collapse to `child[0]` when all incoming signatures agree
     (covering both 1-incoming LCSSA phis and constant-delta merges).
   - `SelectInst`s compute `(trueSig, falseSig)` and collapse to `trueSig` when
     `trueSig == falseSig`.
   - Every phi is inserted into its `treeKey` bucket and, when different, also
     into its top-level `leafKey` bucket. Any phi that encounters a
     non-collapsed `PHINode`/`SelectInst` at any depth whose SCEV
     simplified away from `SCEVUnknown` (for instance a `smin`/`smax`
     select) is marked `ambiguous` and also checked against all same-width phis.

   Every pair `(a, b)` that `preserved()` accepts therefore shares at least one
   bucket (or involves an `ambiguous` phi). Conversely, every pair emitted or
   unioned is still verified by the exact `preserved()` predicate, so no false
   candidates can be introduced.

3. **Linear-time `sameStep` classes.** Inside a bucket, phis that share a
   `sameStep` class (such as $n$ counters all doing `x += 1` or
   `if (c) x += s; else x += 3;`) would otherwise still perform
   $\binom{n}{2}$ pairwise checks just to union into one class. Because
   `sameConstStep` (`steps[i] == steps[j]`) and `sameBodyStep` (`BodyTerms`
   uses only flat linear combinations of `SCEVConstant` and `SCEVUnknown`) are
   each transitive equivalence relations on their own, a class tracks whether its
   members joined purely via `sameConstStep` or purely via `sameBodyStep`. When
   a new phi `j` matches the class representative `rep` by the same pure
   mechanism, `j` is unioned with `rep` and skips redundant comparisons against
   the remaining members of that class. Mixed or non-`sameStep` pairs (such as
   `undef` preheader starts) fall back to checking all members of the class.
   Non-`sameStep` proposed pairs are sorted and deduplicated in `(i, j)` order
   before emitting `propose(phis[i], phis[j])`, followed by union-find ties in
   increasing `j` order, matching the original output order exactly.

## Path-equality candidates: sparse affine rows

In `src/analysis/path_equalities.cpp`, `Affine::coefficients` is changed from a
dense `std::vector<APInt>(phis.size())` to a sorted
`SmallVector<std::pair<unsigned, APInt>, 2>` storing only nonzero entries (with
wrapping-zero products and cancelled sums erased), `phis` lookup uses a
`DenseMap<const Value *, unsigned>`, the per-counter identity check becomes
$O(1)$, and `rows` deduplication uses a `std::set` while preserving insertion
order for `kernel()`. Every affine expression and matrix row is bit-for-bit
identical to the dense implementation.

## Measurements



### Difference candidates: end-to-end `vereda` time to first `Checking bound`

| Probe | n = 400 before | n = 400 after | n = 800 before | n = 800 after | n = 1600 before | n = 1600 after |
|---|---:|---:|---:|---:|---:|---:|
| `distinct_cond` (survey probe) | 0.269 s | 0.038 s | 1.062 s | 0.064 s | 4.783 s | 0.148 s |
| `distinct` | 1.008 s | 0.369 s | 4.561 s | 1.475 s | 22.138 s | 6.084 s |
| `same_const` | 0.803 s | 0.537 s | 3.450 s | 2.155 s | 14.819 s | 8.700 s |
| `same_cond` | 0.663 s | 0.376 s | 2.719 s | 1.434 s | 11.482 s | 5.788 s |

### Direct `differenceCandidates()` timing (after)

| Probe | n = 400 | n = 800 | n = 1600 | Candidates |
|---|---:|---:|---:|---:|
| `distinct` | 0.0058 s | 0.0110 s | 0.0227 s | 0 |
| `same_const` | 0.0057 s | 0.0118 s | 0.0265 s | n - 1 |
| `same_cond` | 0.0049 s | 0.0099 s | 0.0201 s | n - 1 |
| `distinct_cond` | 0.0052 s | 0.0106 s | 0.0229 s | 0 |

`differenceCandidates()` itself now scales strictly linearly (2.0x per
doubling, ~20–27 ms at 1600 phis across all four modes). The remaining
quadratic time in the full `vereda` CLI on `distinct`, `same_const`, and
`same_cond` (5.8 to 8.7 s at 1600 phis, vs 0.15 s on `distinct_cond` which
emits 0 candidates) comes from `reachableCandidates()` deduplicating candidates
via `Candidate::describe()`, which calls `Value::printAsOperand()` without a
shared `ModuleSlotTracker` (rebuilding module slot numbering per candidate).

### Direct `pathEqualityCandidates()` timing (9 branches, 512 paths)

| Counters | before | after | Speedup |
|---:|---:|---:|---:|
| 100 | 0.213 s | 0.108 s | 2.0x |
| 200 | 0.619 s | 0.249 s | 2.5x |
| 400 | 2.023 s | 0.616 s | 3.3x |

## Tests

- Added `tests/difference_buckets.cpp` (`vereda/difference_buckets`), comparing
  `differenceCandidates()` against an embedded copy of the original pairwise
  algorithm for exact equality (including order) across merge phis with
  reversed edges, selects, collapsed selects/merges, `smin`/`smax` selects,
  `i1`/`i8`/`i32` widths, `undef` starts, mixed `constantStep`/`BodyTerms`
  classes, nested loops with `SCEVAddRecExpr` and LCSSA phis, multi-backedge
  loops, and 64/400-phi wide loops, plus sparse `pathEqualityCandidates()`
  wrapping/cancellation and 200-counter scaling checks.
- Full `vereda` suite (`ctest --test-dir build -L vereda -j8`) passes.

Follow-up issues: #1569

Review correction for PR #1570: whole-loop tree and leaf keys cannot cover a
pair that matches by direct SCEV delta on one latch and merge-phi recursion on
another. The two-latch `select true, a+1, a+5` versus `b+1`, followed by
matching merges of steps 1 and 2, reproduced this omission (zero candidates
versus one from the old pairwise reference). Removing the depth guard from
both ambiguity checks covers simplified selects and merge phis at depth zero
on every latch as well as interior nodes. A non-collapsed node whose SCEV is
simplified can bypass its structural children in `preserved()`, so its header
phi must use the existing all-pairs fallback regardless of depth; a collapsed
node already has the common child signature. The exact predicate still checks
every fallback pair. Tests now exercise the reported case with either latch
holding the select, plus 400 fixed-seed (1570) generated loops with two to four
latches, four to eight counters, constant/variable steps, direct updates,
constant/variable-condition selects, and ordinary/collapsed/reordered merge
phis. LLVM verifies every test module, and candidate equality includes order. This
also exposed an existing fixture with an add between merge phis; moving the
add below all phis makes that IR valid without changing its computation.
The 400-phi and sparse-row count checks remain, but wall-clock assertions were
removed because load and debug builds can exceed those limits.

The corrected focused test passes, with no further mismatches in the 400
randomized comparisons. The full `vereda` suite passes.
