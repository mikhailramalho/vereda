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

Every linear chain layout is a valid model of the full free-order constraints.
The chain orders the ranges `reserve()` builds (an observed object from its base
to its last byte, an empty one keeping one byte; a hidden one widened by a byte
on each side): each range in placement order starts above the end of the one
before it, with heap objects above `FirstPage` and `lowEnd`. A first version
compared bases with the previous one past (`b_i > past_{i-1}`), which let a
hidden object start one byte after an empty observed one, a layout free order
rejects.

1. When `Memory::deferFreeOrder` is enabled (set by `BMCState`), `Memory::place`
   records each range in a shared `FreeOrderState::deferred` vector instead of
   immediately emitting pairwise disjunctions and bitonic runs, and emits only
   an O(N) chain constraint guarded by a fresh Boolean literal `chainOrder`:
   `chainOrder && active => start > chainEnd`.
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
   `finishedLoops` never records a loop as finished without full free order),
   marks the verdict `deferred`, and advances to the next bound without
   emitting free-order constraints. Such a bound is not a base case: see
   "Soundness fixes" below for where it gets decided exactly.
5. Whenever safety (`UNSAT`) would actually be claimed (all phases `UNSAT` under
   incremental BMC, or any `UNSAT` phase under fixed `--unwind` or
   `--multi-property`), `Terms::releaseChainOrder()` asserts `!chainOrder`,
   emits the exact #2229 pairwise/bitonic-run constraints for every recorded
   range, and re-checks the `UNSAT` claims under full free order.

## Soundness fixes

An adversarial review of the first version found that only its SAT answers
under the chain order were final, while several UNSAT answers under it were
trusted. Probes compared main (`d2f9b7e95`), the first version (`1e24538ae`)
and the fixed one; tests `vereda/chain_order_*` keep them.

1. Wrong TRUE in k-induction. When the program checks were UNSAT under the
   chain order and a bound cut was SAT, `decide` returned the cut, `bmc`
   turned it into `BoundTooSmall`, and the k-induction loop took that as a
   base case holding up to `k`. `onepast_loop.c` (`a + 2 != b` before an
   endless loop) and `kloop_lt.c` (`&a < &b` in the first iteration) gave
   SUCCESSFUL with `--k-induction` (`-m32` and `-m64`); main gave FAILED. Now
   `decide` and `decideNonIncremental` report such a verdict as
   `Verdict::deferred`, `bmc` records the largest deferred bound
   (`deferredBound`), and before "Proved by k-induction" the driver decides
   bound `k` again in a fresh state under the exact order (`exactBaseAt`).
   The parallel base worker (`--k-induction-parallel`) and a walk with an
   incomplete part always decide exactly.
2. Lost FAILED. With the cut open at every bound, the chain order was never
   released and the run ended with UNKNOWN at bound 384 (`loop_lt.c`,
   `heap_lt.c`, `kloop_lt.c`, `onepast_loop.c`, `join6_lt.c`). Before that
   UNKNOWN the driver now decides the last bound exactly, which finds those
   failures. `join5_lt.c`, whose loop is walked one bound at a time, still
   does not reach bound 384 within 120 s (main fails it at bound 1, as the
   first version did not): a failure that only free order allows, behind a
   loop that never closes, is found only at the last bound or when the
   inductive step holds. Deciding bound 1 exactly instead (as main does)
   brings back the 120 s timeout on `cxusb` below.
3. Split-path lemma. `checkJoined` asserted `!claim` after every incoming path
   was UNSAT, also when those answers held only under the chain order; after
   the release the recheck was UNSAT by construction, also at later bounds
   with `--incremental-solver` or `--k-induction`. `split_loop0.c` (a claim
   joined from five `goto`s in the first loop iteration) gave SUCCESSFUL with
   `--incremental-solver`, `--k-induction` and both. The lemma is now
   `chainOrder => !claim` when the chain order was assumed.
4. Results listing. When a program check failed, the checks before it that
   were UNSAT only under the chain order were listed as passed, also outside
   the deferred pass (`--no-incremental-bmc --unwind 1`). They are now rechecked
   in one exact query after the release and listed only when it is UNSAT, so
   `esbmc/deref_unmodelled_free_interior` still lists its passed checks.
5. Chain order a subset of free order, as described above (by reading; a
   hidden object's address cannot be compared, so no probe shows it).
6. `--dump-smt` and `--dump-smt-only` asserted `chainOrder` in the dumped
   formula; they now release the chain order first and dump the exact one.

Probe verdicts, main / first version / fixed:

| Probe | Flags | Main | First version | Fixed |
|---|---|---|---|---|
| `onepast_loop.c` | (default) | FAILED | UNKNOWN (384) | FAILED |
| `onepast_loop.c` | `--k-induction` | FAILED | SUCCESSFUL | FAILED |
| `kloop_lt.c` | `-m32`, `-m64` | FAILED | UNKNOWN (384) | FAILED |
| `kloop_lt.c` | `-m32`/`-m64 --k-induction` | FAILED | SUCCESSFUL | FAILED |
| `loop_lt.c`, `heap_lt.c` | `-m32`/`-m64`, with and without `--k-induction` | FAILED | UNKNOWN (384) | FAILED |
| `join6_lt.c` | (default), `--k-induction` | FAILED | UNKNOWN (384) | FAILED |
| `join4_lt.c` | `--k-induction` | FAILED | SUCCESSFUL | FAILED |
| `split_loop0.c` | `--incremental-solver`, `--k-induction`, both | FAILED | SUCCESSFUL | FAILED |
| `join5_lt.c` | (default), `--k-induction` | FAILED | timeout (120 s) | timeout (120 s) |
| `mem_gt.c`, `memjoin_gt.c` | valid-memsafety | FALSE_DEREF | FALSE_MEMTRACK | FALSE_MEMTRACK |

The other 59 probe runs agree with main, among them every `--multi-property`,
`--no-incremental-bmc --unwind 2` and `--unwind 2 --no-unwinding-assertions`
run and the termination probes. Both memtrack verdicts are real: when the second `malloc` fails, the program
returns without freeing the first block, and the chain order only changes
which violation the solver meets first.

Driver tasks after the fixes (`--k-induction -m64`, 8 GB address space, run
two at a time on 16 cores):

| Task | Main (`d2f9b7e95`) | First version | Fixed |
|---|---|---|---|
| `s2io` clk1 (150 s, unreach-call) | stuck at `k = 1` | reached `k = 1,105` | reached `k = 1,155` |
| `locktorture` (120 s, unreach-call) | timeout | `FALSE`, 0.8–1.3 s | `FALSE`, 0.9–1.7 s |
| `cxusb` kernel-locking-mutex (120 s, valid-memsafety) | timeout | `FALSE`, 31 s, 347 MB | `FALSE`, 52 s, 2,787 MB |

The `cxusb` cost is fix 4: the check before the failing one passed only
under the chain order, and listing it as passed takes one exact query after
the release, about 20 s and 2.4 GB here.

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
- All 20/20 `check-guard-mutation` false-proof mutants caught. After the
  soundness fixes, two more CI mutants drop the exact base before a
  k-induction proof (`chain_order_kloop.c`) and the chain-order guard on the
  split-path lemma (`chain_order_split_lemma.c`); all 22 are caught.
- After the soundness fixes the full `-L vereda` suite passes (9,082 tests,
  without `sc_native` and `return_address@run2`).
- Full `-L vereda` suite passes (only native-binary `vereda/sc_native` hit a
  10 s pthread barrier timeout under `taskset`).
- `esbmc-*` suites: 2,929/2,930 completed within 290 s with 0 failures.

Follow-up issues: none
