# Shared numerical abstract-domain operations for #2239

Follow-up to #2236 and #2219.

`src/analysis/intervals.cpp` and `src/analysis/thread_invariant.cpp` both operate
on LLVM's `ConstantRange` and previously duplicated wrapped arithmetic transfer,
two-sided `ICmpInst` refinement, range joins, and widening. Extracting those
operations into `src/analysis/numerical.h` and `src/analysis/numerical.cpp`
keeps exploration and proof obligations separate while letting both callers
share one implementation of the numerical primitives.

## Extracted operations and caller boundaries

- **Wrapped arithmetic and transfer** (`zeroRange`, `negateRange`, `evalBinary`,
  `evalCast`, `evalICmp`, `evalSelect`, `atomicRMWBinaryOp`): `evalBinary`
  explicitly over-approximates poison-capable operations (`udiv`/`urem` when the
  divisor range contains 0, `sdiv`/`srem` when the divisor contains 0 or
  `INT_MIN / -1` is possible, and `shl`/`lshr`/`ashr` when the shift amount can
  be at least the bit width) to the full range instead of letting
  `ConstantRange` drop poison outcomes.
- **Comparison refinement** (`refineICmp`): two-sided `makeAllowedICmpRegion`
  intersection returning both refined operands and a feasibility flag.
- **Joins, widening, and narrowing** (`joinRange`, `widenUnsignedExtrema`,
  `widenSignedThresholds`, `joinOrWiden`, `narrowRange`, `WidenPolicy`):
  widening policy is explicit so `intervals.cpp` retains signed threshold
  widening (`WidenPolicy::SignedThresholds`) and two descending narrowing passes,
  while `thread_invariant.cpp` retains unsigned extrema widening
  (`WidenPolicy::UnsignedExtrema`) after three loop-header updates.
- **Modular differences** (`differenceFromRanges`, `projectDifference`,
  `SparseDifferences<Key, MaxPairs>`): manages canonicalized `min(a,b) - max(a,b)`
  ranges with write invalidation (`forget`), offset transfer (`shiftedFrom`),
  and explicit-policy joins (`joinWith`). `relate` unconditionally updates or
  erases an existing pair even when the table is at `MaxPairs`, preventing stale
  relations if a caller updates without forgetting first.
- **Relation to `differences.cpp`**: `src/analysis/differences.cpp` is a
  SCEV-based structural loop-header PHI candidate generator that proposes
  symbolic `a - b == a_0 - b_0` equalities for the walker's inductive step to
  check. It does not maintain an abstract state or treat candidates as proved
  facts, so it remains separate from `SparseDifferences`.
- **PHI type guard in `thread_invariant.cpp`**: non-integer PHIs (such as
  pointer PHIs fed by an `alloca`) now forget their key instead of copying the
  incoming key's `Fact`.

## Verification

- **Unit tests (`tests/numerical_domain.cpp`, `vereda/numerical_domain`)**:
  covers wrapped arithmetic, poison-capable division/remainder/shift
  over-approximation, signed and unsigned comparisons and refinement, singleton
  and full ranges, `evalSelect`, joins, unsigned-extrema and signed-threshold
  widening convergence, modular difference projection, write invalidation, and
  existing-pair updates/erasure at `MaxPairs`.
- **Regression suites**: all 1,655 tests matching
  `vereda/(numerical_domain|persistent_intervals|difference_buckets|sc_invariant|interval|kinduction|induct)`
  passed with zero failures.
- **Isolated `threadInvariant` comparison against #2236** across all 407 TRUE
  and 384 FALSE `unreach-call` tasks in SV-Benchmarks `Concurrency.set` (8
  workers, 10 s cap per task, LLVM 23.1.6):

| Set | #2236 proofs | #2239 proofs | #2239 sum s |
| --- | ---: | ---: | ---: |
| All 407 TRUE | 35 | 35 | 73.89 |
| All 384 FALSE | 0 | 0 | 288.49 |

All 35 TRUE proofs from #2236 survived, and 0 of the 384 unsafe programs were
proved safe (1 Clang error on `atomic-qual-cast`, matching #2236).

Follow-up issues: #2241
