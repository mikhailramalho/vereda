# Walk speed on vmwgfx driver tasks

Baseline commit: `249c917c` (`origin/main`).

## Problem

On `vmwgfx` SV-COMP tasks (`--unwind 1 --no-unwinding-assertions --property unreach-call`), the walker spent most of its time in term lookup, syntactic guard entailment, and pointer-candidate collection before ever reaching the solver:

- `Terms::node`: ~18–24% self time from random lookups into the large `DenseMap<const void *, Slot> nodes`.
- `Terms::entails` and its `implied` pair map: ~22–28% combined, driven by both repeated queries against `Memory::context` (including `Memory::side` allocating throwaway `Not` terms) and one-shot subsumption checks on large `Or`-DAG reachability guards in `Memory::havocCall` and `Memory::pointers`.
- `Memory::candidates` / `collectCandidates`: ~18% on `ldv_main2`, recomputing object sets for the same pointer terms repeatedly.
- `Memory::fromAddress`: ~44% inclusive on `ldv_main3`, building and immediately discarding `t.sub(a, o.base)` and `t.ule(x, o.size)` for every exposed object before replacing `within` with aligned-block or fresh-endpoint comparisons.
- `llvm::xxh3_64bits`: 2.7–6.5% from `llvm::hash_combine` in `Terms::hashKey` and `Memory::pointers::WalkKeyInfo`.

## Changes

1. **`Terms::node` direct-mapped cache (`src/encode/terms.{h,cpp}`):** Added an 8192-entry (128 KB) direct-mapped `nodeCache` inlined in `Terms::node`, updated on `Terms::make` insertion and freed in `releaseWalkTables()`. Also skipped `nodes` lookup for `Deferred` local terms via `Term::isLocal()`.
2. **`Terms::entails` hybrid cache, `entailsNot`, and `entailsFast` (`src/encode/terms.{h,cpp}`, `src/memory/memory.cpp`):**
   - Added zero-allocation `Terms::entailsNot` (using `memoFind` for `Op::Not`) and switched `Memory::side` and guard-splitting sites to it.
   - Replaced the unbounded `DenseMap` `implied` pair table with an 8-slot exact `entailCache` (promoted after 4 hits, with 8-step outer `And`-peeling and zero-sort `DenseSet` intersection for `Or` nodes) backed by a fixed 16384-entry (384 KB) direct-mapped `entailPairCache` for one-shot queries.
   - Added a bounded `And`-only `Terms::entailsFast` (16 steps, stack-only, no cache pollution) for the three optional subsumption checks before `Terms::joinGuards` in `Memory::havocCall` and `Memory::pointers`.
3. **`Memory::candidates` cache and concrete fast path (`src/memory/memory.{h,cpp}`):** Added a bounded (65536-entry) per-pointer cache `pointerCandidates[2]` invalidated alongside `arrayCandidates`, plus a constant-object fast path before map lookup.
4. **`Memory::pointers` dead-arm pruning and hash mix (`src/memory/memory.cpp`):** Cached `side(c)` in `choicePick` during the reachability pass so dead choice arms are pruned before building `parents`/`terms`/`written`, moved `pointers(st)` after the `!start.empty()` check in `havocCall`, and replaced `llvm::hash_combine` with a direct 64-bit integer mix in `WalkKeyInfo` and `Terms::hashKey`.
5. **`Memory::fromAddress` dead-term avoidance (`src/memory/memory.cpp`):** When an address cannot cancel `o.base` (not constant, `Add`, `Sub`, `Ite`, or `o.base`) and the object uses aligned-block or fresh-endpoint containment, build that containment condition directly instead of allocating and discarding `a - o.base` and `ule(a - o.base, o.size)`.

## Alternatives tried and discarded

- **Unconditional `entailedOf` vector builder per guard:** Spent 57% of CPU in `set_union`/`set_intersection` on one-shot `cond` guards in `Memory::pointers` (`ldv_main3`: 72.6 s vs 76.0 s baseline).
- **1-entry `And`-only cache with `entailsDirect` fallback:** Because `context` contains `Or` nodes after the first merge, every false query fell through to `entailsDirect` (`ldv_main3`: 80.0 s).
- **256-slot `DenseMap`-indexed `entailCache` persisting all intermediate `Or` nodes:** Added `DenseMap` lookup overhead on every call and increased `Or`-set copying (`ldv_main3`: 55.9 s vs 51.7 s with 8 slots).
- **Pair-cache-only (`entailPairCache` without `entailCache`):** Cold literals against `context` re-walked up to 256 nodes each (`ldv_main3`: 63.1 s).

## Measurements

Measured on `ldv-linux-3.4-simple/32_7_cilled_const_ok_linux-32_1-drivers--gpu--drm--vmwgfx--vmwgfx.ko-ldv_main3_sequence_infinite_withcheck_stateful.cil.out.c` (`--unwind 1 --no-unwinding-assertions --dump-smt-only --property unreach-call`, 8 GiB address-space limit, 8 reserved CPUs):

| Variant | Walk time (s) | Walk peak RSS (MB) | Total peak RSS (MB) | Checks / symbols |
|---|---:|---:|---:|---|
| Baseline (`249c917c`), paired runs | 73.1 / 83.4 (mean 78.2) | 4291 | 5835 | 1 / 1069 |
| Final (before SplitMix64), paired runs | 62.9 / 52.8 (mean 57.9, -26%) | 4565 | 5702 (-133) | 1 / 1069 |
| Final (with SplitMix64) | 50.7 | 4561 | 5701 (-134) | 1 / 1069 |

Profile shift on `ldv-consumption/...vmwgfx.ko-ldv_main2_sequence_infinite_withcheck_stateful.cil.out.c` (12 s `perf record` samples):

- `Terms::node`: 18.4% → 6.0% (`nodeSlow`)
- `Terms::entails` + pair cache: 22.0% → 1.5% (`entailsFast`)
- `Memory::collectCandidates`: 18.1% → <1%

Remaining gap: `ldv_main2` and `ldv-linux-3.7.3/main3` still hit OOM (~6.8–7.2 GB under an 8 GiB limit) due to total term volume and deep indirect-call dispatch chains through symbolic function pointers.

## Verification

- All C++ `unit` tests passed (`ctest -L unit`).
- 228/228 targeted `vereda` tests (`opaque_escape`, `havoc`, `from_address`, `provenance`, `entail`, `guarded_pointer`) passed.

Follow-up issues: #2282
