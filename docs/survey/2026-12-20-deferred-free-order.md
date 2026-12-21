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

Two adversarial reviews found that only SAT answers under the chain order were
final, while several UNSAT answers under it were trusted. The rule now is that
under the chain order only a SAT answer stands; every result that would rest
on an UNSAT seen with `chainOrder` assumed is first decided in the exact order.
Probes compared main (`d2f9b7e95`), the first version (`1e24538ae`), the first
round of fixes (`2dcddb7a4`) and the final one; tests `vereda/chain_order_*`
keep them.

1. Wrong TRUE in k-induction. When the program checks were UNSAT under the
   chain order and a bound cut was SAT, `decide` returned the cut, `bmc`
   turned it into `BoundTooSmall`, and the k-induction loop took that as a
   base case holding up to `k`. `onepast_loop.c` (`a + 2 != b` before an
   endless loop) and `kloop_lt.c` (`&a < &b` in the first iteration) gave
   SUCCESSFUL with `--k-induction`; main gave FAILED. Now `decide` and
   `decideNonIncremental` report such a verdict as `Verdict::deferred`, `bmc`
   records the largest deferred bound (`deferredBound`), and before "Proved by
   k-induction" the driver decides bound `k` again in a fresh state under the
   exact order (`exactBaseAt`). The parallel base worker
   (`--k-induction-parallel`) and a walk with an incomplete part always decide
   exactly.
2. Lost FAILED. With the cut open at every bound, the chain order was never
   released and the run ended with UNKNOWN at bound 384, or never ended under
   `--unlimited-k-steps` (which `--property-file` implies). While a deferred
   bound is open, the driver now also decides exactly at bounds 8, 64, 512,
   and so on, and at the last bound. Bound 1 is left out on purpose: deciding
   it exactly is what keeps main at `k = 1` on `s2io` and `cxusb`.
3. Split-path lemma. `checkJoined` asserted `!claim` after every incoming path
   was UNSAT, also when those answers held only under the chain order; after
   the release the recheck was UNSAT by construction. `split_loop0.c` (a claim
   joined from five `goto`s in the first loop iteration) gave SUCCESSFUL with
   `--incremental-solver`. The lemma is now `chainOrder => !claim` when the
   chain order was assumed.
4. Wrong failure. A failure found after checks that held only under the chain
   order is not the one exact solving reports when one of those checks can
   fail in the exact order: `memkind_lt.c` (a null dereference if `!(&a <
   &b)`, then a leak) gave `FALSE_MEMTRACK` where main gives `FALSE_DEREF`, and
   so did `cxusb` kernel-locking-mutex below, which is labelled
   `false(valid-deref)`. The first round rechecked those checks after
   reporting the failure, which only fixed the list of passed checks. Now,
   before a failure other than a bound cut is reported, one exact query
   rechecks the checks that passed only under the chain order, and a second
   one gives the failure's model back; if the first is not UNSAT, every phase
   is decided again in the exact order and only that result is printed (one
   counterexample, also with `--k-induction-parallel`). The optional joint
   counterexample search (#1415) searches in the exact order, since the parent
   may pass a check under the chain order meanwhile; under the chain order
   `dbl_lt_p2.c` reported its second assertion where the first one also fails.
5. Chain order a subset of free order: a zero-size observed object no longer
   lets the next object start at its base plus one (by reading).
6. `--dump-smt` and `--dump-smt-only` asserted `chainOrder` in the dumped
   formula; they now release the chain order first and dump the exact one.
7. Few observed objects (from a later revision of this change). With fewer
   observed objects than pointer bits, the first query releases the chain
   order (`Terms::hasDeferredFreeOrder`), so small programs are solved as on
   main. This brings back main's times on small programs and keeps the gain
   on the drivers, which observe hundreds of objects. The tests therefore
   observe 32 more globals and run with `-m32`, so that they still take the
   chain path (the two chain-order guard mutations below fail without it).

Probe verdicts. The 211 probes of the second review and the 83 of the first
(`--k-induction`, `--k-induction-parallel`, `--unlimited-k-steps`,
`--property-file`, `--multi-property`, `--incremental-solver`, `--unwind`,
`-m32`) all give main's verdict and main's property kind; with two objects
they now run in the exact order from the start. The probes below observe 72
globals and so take the chain path (120 s per run, 300 s in the last column):

| Probe | Flags | Main | `2dcddb7a4` | Final, 120 s | Final, 300 s |
|---|---|---|---|---|---|
| `after_lt_p2.c` | (default), `--k-induction`, `--unlimited-k-steps` | FAILED, 95–109 s | timeout | timeout | FAILED, 156 s (main 96 s) |
| `after_lt_p2.c` | `--k-induction --k-induction-parallel` | FAILED, 95 s | FAILED, 84 s | FAILED, 96 s | |
| `pf_after_lt_p2.c` | unreach-call, with and without `--k-induction` | `FALSE_REACH`, 107–111 s | timeout | timeout | |
| `memkind_lt_p2.c` | valid-memsafety, four flag sets | `FALSE_DEREF`, 114–119 s (one timeout) | `FALSE_MEMTRACK` | timeout | `FALSE_DEREF`, 287 s (main 94 s) |
| `dbl_lt_p2.c` | four flag sets | timeout | `FAILED` (second assertion) | timeout | timeout (main too) |
| `twoasrt_lt_p2.c` | four flag sets | timeout | `FAILED` (second assertion) | timeout | |

No run gives SUCCESSFUL or another property kind than main; where main answers,
it takes over 90 s, and the final version is slower because it first tries the
chain order up to bound 8.

Driver tasks (`--k-induction -m64`, 8 GB address space, three runs at a time on
16 cores):

| Task | Main (`d2f9b7e95`) | `2dcddb7a4` | Final |
|---|---|---|---|
| `s2io` clk1 (150 s, unreach-call) | stuck at `k = 1` | reached `k = 1,235` | reached `k = 1,233` |
| `locktorture` (120 s, unreach-call) | timeout | `FALSE`, 1.68 s, 127 MB | `FALSE`, 1.77 s, 127 MB |
| `cxusb` kernel-locking-mutex (120 s, valid-memsafety) | timeout | `FALSE_MEMTRACK` (wrong kind), 59 s, 2,785 MB | timeout at `k = 3` |

On `cxusb` the chain order finds the leak at `k = 3`; the exact recheck shows
that a check before it can fail too, and deciding `k = 3` again in the exact
order does not finish within 120 s, as on main.

Small benchmarks, three runs each:

| Test | Main | `2dcddb7a4` | Final |
|---|---|---|---|
| `thread_handle_guarded_array` (unreach-call) | 5.8–6.2 s | 11.1–11.8 s | 5.9–6.2 s |
| `chain_order_loop` (`-m64 --k-induction`, before padding) | 0.18–0.19 s | 1.48–1.52 s | 0.18 s |
| `chain_order_heap` (`--k-induction`, before padding) | 0.19 s | 1.56–1.59 s | 0.18–0.19 s |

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
- After the soundness fixes the full `-L vereda` suite passes (9,084 tests,
  without `sc_native` and `return_address@run2`).
- Full `-L vereda` suite passes (only native-binary `vereda/sc_native` hit a
  10 s pthread barrier timeout under `taskset`).
- `esbmc-*` suites: 2,929/2,930 completed within 290 s with 0 failures.

Follow-up issues: none
