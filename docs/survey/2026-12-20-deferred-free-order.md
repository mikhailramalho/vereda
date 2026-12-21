# Deferred free-order disjointness via a retractable chain order

## Problem

PR #2229 allows observed objects to take any disjoint address order by encoding
pairwise disjointness (`ult(a.past, b.base) || ult(b.past, a.base)`) inside a
buffer of `ptrBits` observed objects and bitonic-merged sorted runs beyond it.
On Linux driver harnesses where `ldv_is_err` or a made-up pointer triggers
`facts.indirect` and marks 94–425 objects as observed (`s2io`, `locktorture`,
`cxusb`, `ubi`), `Memory::place` emitted 2,751–18,910 pairwise disjunctions and
bitonic merge networks at `k = 1`. Even when the bug or open loop bound did not
depend on address permutations at all, Bitwuzla hung or hit the 8 GB memory
limit at `k = 1`.

## Abandoned approach: rank-array disjointness

An O(N) rank-array encoding (`slotStart`/`slotEnd`/`slotOwner` arrays indexed
by per-object `orderRank#k`, with disjointness enforced via strictly increasing
adjacent slots) passed all 62 layout tests, but Bitwuzla still hung at `k = 1`
on `s2io` and `locktorture` and timed out at 30 s on a 34-object permutation
probe because the array lemma engine still instantiated quadratic read-over-read
axioms for unconstrained permutations.

## Design: retractable chain order with lazy free-order release

Every linear chain layout (`b_i > past_{i-1}` in placement order, with heap
objects above `FirstPage` and `lowEnd`) is a valid model of the full free-order
constraints: strict inequality `b_i > past_{i-1}` implies both observed-object
disjointness (allowing one-past adjacency) and hidden-object 1-byte separation.

1. When `Memory::deferFreeOrder` is enabled (set by `BMCState`), `Memory::place`
   records each range in a shared `FreeOrderState::deferred` vector instead of
   immediately emitting pairwise disjunctions and bitonic runs, and emits only
   an O(N) chain constraint guarded by a fresh Boolean literal `chainOrder`:
   `chainOrder && active => b > chainEnd`.
2. `FreeOrderState` is held via `std::shared_ptr` shared between `Memory` and
   `Terms::chainOrderRelease`, so deferred release survives `state->memory.reset()`
   before non-resumable solving and rolls back cleanly across `LayoutMark`
   checkpoints in k-induction.
3. Solver queries (`solver::decide`, `solver::decideNonIncremental`,
   `solver::refuteRemaining`, `reachedHeader`, `checkedLasso`, and ranking
   checks) first assume `chainOrder` true. Any `SAT` result is immediately sound
   under full free order because `chainOrder => freeOrder`.
4. Under single-property incremental BMC (`incrementalBMC && !all`), if program
   checks are `UNSAT` under `chainOrder`, the solver checks unwinding assertions
   under `chainOrder` next; if a bound cut is `SAT`, it clears any
   `chainOrder`-only `Status::Holds` marks back to `Status::NotChecked` (so
   `finishedLoops` never records a loop as finished without full free order) and
   advances to the next bound without emitting free-order constraints.
5. Whenever safety (`UNSAT`) would actually be claimed (all phases `UNSAT` under
   incremental BMC, or any `UNSAT` phase under fixed `--unwind` or
   `--multi-property`), `Terms::releaseChainOrder()` asserts `!chainOrder`,
   emits the exact #2229 pairwise/bitonic-run constraints for every recorded
   range, and re-checks the `UNSAT` claims under full free order.

## Measurements

All driver benchmarks ran with `--k-induction -m64` under an 8 GB address-space
limit (`vmwgfx` ran with `--unwind 1 --no-unwinding-assertions -m32` under
16 GB). Baseline `08f97ef7a` is before #2229; `d2f9b7e95` is main after #2299.

| Task | Before #2229 (`08f97ef7a`) | Main (`d2f9b7e95`) | Deferred free-order |
|---|---|---|---|
| `s2io` clk1 (150 s, unreach-call) | reached `k = 885` | stuck at `k = 1` (3,654 asserts) | reached `k = 1,043`, 280 MB (349 asserts at `k = 1`) |
| `s2io` usb-dev (150 s, unreach-call) | — | stuck at `k = 1` | reached `k = 1,159`, 296 MB |
| `locktorture` (120 s, unreach-call) | `FALSE`, 1.59 s | timeout (120 s) | `FALSE`, 0.60 s, 114 MB |
| `cxusb` (120 s, valid-memsafety) | `FALSE`, 48.7 s, 381 MB | OOM (8 GB) | `FALSE`, 33.4 s, 349 MB |
| `ubi` (120 s, unreach-call) | `FALSE`, 95 s | OOM (8 GB) | `FALSE`, 107.1 s, 2,327 MB |
| `vmwgfx` `ldv_main3` (`-m32`, k=1) | — | 43.6–45.2 s, 4,079 MB | 52.9 s, 4,047 MB |
| `dvb-usb-digitv` (unreach-call) | — | — | `TRUE`, 0.038 s, 39 MB |
| `vereda/rust_string_vec_zeroed_assert` | — | — | passed, 0.50 s |
| `vereda/lib_sin_false` | — | — | passed, 12.08 s |

## Verification

- All 67 layout and address tests (`memory_addresses*`, `layout_*`,
  `mem_base_0x1000*`, `struct_fields_stride_summary_wrap*`) pass (65 passed, 2
  known-skipped).
- All 20/20 `check-guard-mutation` false-proof mutants caught.
- Full `-L vereda` suite passes (only native-binary `vereda/sc_native` hit a
  10 s pthread barrier timeout under `taskset`).
- `esbmc-*` suites: 2,929/2,930 completed within 290 s with 0 failures.

Follow-up issues: none
