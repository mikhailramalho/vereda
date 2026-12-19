# Sound whole-program points-to and static race proofs (#15)

## Local branches audit

Checked the four local Andersen branches against `main`:
- `local/1798-andersen-integration` (`Andersen` hints), `local/andersen-phi`
  (`Merges` for non-header PHIs in `global_pointer_slots.cpp`),
  `local/andersen-index` (bounded integer expression enumeration in GEP
  indices), and `local/andersen-cost` (`objectsOnly` pointer invariants) were
  all already merged into `main` via `#1798` and `#1800`.

## Changes

- **Sound whole-program points-to (`analysis::PointsTo` in
  `src/analysis/andersen.{h,cpp}`):** Added a sound field-insensitive
  inclusion-based may-points-to analysis alongside the existing `Andersen`
  hint generator. It tracks globals, static allocas, heap allocation sites
  (`malloc`, `calloc`, `realloc`, `aligned_alloc`, `valloc`, `strdup`,
  `strndup`), functions, `memcpy`/`memmove`/`memset`, `pthread_create` worker
  argument flow, `pthread_join` return slots, direct and indirect calls,
  `ptrtoint`/`inttoptr`, and opaque-call escapes. Any pointer that may alias
  escaped or external memory is marked `complete = false`, so consumers fail
  closed.
- **Static race proofs over heap and indexed memory (`src/analysis/race.cpp`):**
  Replaced constant-offset-only base resolution with `PointsTo::targets`.
  Constant in-bounds offsets retain exact byte intervals (out-of-bounds
  constant offsets still bail out); symbolic offsets and heap allocation sites
  cover the whole object conservatively. Added support for pointer writes,
  `pthread_create` with non-null worker arguments, `pthread_mutex_init` before
  spawn, singleton-resolved mutex pointers, `malloc`/`calloc`/`free`,
  `memcpy`/`memmove`/`memset`, `sleep`/`usleep`/`sched_yield`, and constant
  non-`%n` `printf`/`puts`/`putchar` (recording reads of pointer arguments),
  recognizing linked C library models via `ir::hasLibrarySemantics`.

## Benchmark results (`no-data-race.prp`, 10 s cap)

Measured across all 445 `no-data-race.prp` tasks in `weaver`,
`goblint-regression`, and `pthread` (Clang 23, Bitwuzla):

| Suite | Baseline `TRUE` (static) | Head `TRUE` (static) | Delta | Wrong verdicts |
|---|---:|---:|---:|---:|
| `weaver` | 75 (74) | 163 (162) | +88 (+88) | 0 |
| `pthread` | 24 (19) | 38 (34) | +14 (+15) | 0 |
| `goblint-regression` | 84 (43) | 87 (53) | +3 (+10) | 0 |
| **Total (445 tasks)** | **183 (136)** | **288 (249)** | **+105 (+113)** | **0** |

Wall time for the 445-task run dropped from 126.7 s to 64.9 s. All four sample
tasks named in `#15` (`weaver/array-eq-symm.wvr.c`,
`goblint-regression/13-privatized_04-priv_multi_true.i`, `pthread/stack-1.i`,
and `pthread/queue.i`) now prove `TRUE` statically in 0.010–0.011 s.

## Follow-up

Remaining work under `#15` (k-induction with allocations in loops and
historical allocations using `PointsTo`, plus remaining `goblint-regression`
mutex patterns) continues in a follow-up PR.

## Pointer bytes copied through non-pointer accesses

The analysis above moved targets only through pointer-typed stores. Integer and
character loads and stores of pointer bytes neither moved targets nor made a cell
incomplete, so a pointer loaded after `*(long *)&dst = *(long *)&src`, a union
copy, a byte loop or a struct assignment got a complete empty set, and a mutex
pointer redirected this way still resolved to its old singleton. Struct
assignment compiles to `memcpy`, which ir links to the C model (a byte loop with
a body), so the `MemTransferInst` case never ran. All five such programs were
proved race-free statically while main finds the race.

Non-pointer stores (and integer `atomicrmw`/`cmpxchg`) now store an unknown value
through an unknown offset: every object the address may reach collapses and its
pointer contents become incomplete, for targets found later too. Non-pointer
loads read the whole object and escape whatever pointers it may hold, as
`ptrtoint` does. A collapsed object's summary is incomplete, since unaligned or
partial accesses may assemble a pointer from pieces of different stores. Linked
library models go through their library semantics instead of their bodies:
`memcpy`/`memmove`, `realloc` and `strdup`/`strndup` are transfers that keep the
source targets as hints but mark the destination incomplete and escape the
source's pointees; `memset` (also a zero fill) invalidates the destination; any
other model escapes its pointer arguments and everything reachable from them.
An escaped object now also escapes its contents, and an escaped function is
analysed with unknown pointer arguments. Nonzero scalar initializers and
`ptrtoint` constants make their global incomplete. Mutex resolution still needs
a complete singleton. The race proof keeps disjointness, ordering and locks,
but drops the thread-private local shortcut once any accessed object's stored
contents are incomplete.

The five programs give `FALSE_DATARACE` at `-m32` and `-m64`
(`tests/vereda/data_race_bytes_*_false.c`); twins whose copied pointer reaches
an object only one thread touches stay `TRUE` (`*_safe.c`).

All 1188 `no-data-race.prp` tasks under `pthread*`, `goblint-regression` and
`weaver`, 60 s and 4 GB each, before and after this correction:

| | `TRUE` (static) | `FALSE_DATARACE` | Unknown (timeout, out of memory) |
|---|---:|---:|---:|
| Before | 695 (594) | 246 | 247 (213, 31) |
| After | 692 (589) | 246 | 250 (216, 31) |

Neither build gives `TRUE` on a task labelled false or `FALSE_DATARACE` on one
labelled true. In the three folders of the table above, 292 tasks are `TRUE`
(249 static) before and 290 (245 static) after. Three tasks drop from `TRUE` to
a timeout: `pthread-ext/04_incdec_cas`, where the private local shortcut no
longer applies, and `weaver/popl20-prod-cons-eq.wvr` and
`weaver/popl20-bad-dot-product-alt.wvr`, whose arrays of pointers are written at
symbolic indices and so collapse into an incomplete summary.
`goblint-regression/09-regions_09-arraylist` (an integer store to a list node
and a store into the slot array at a symbolic index collapse them) and
`pthread/bigshot_s` (its string models are now opaque to the points-to graph)
lose the static proof but stay `TRUE`. No other verdict changes.

These losses come from rules coarser than soundness needs: an aligned store of
at most one pointer's width overlaps one field only; a symbolic offset whose
stride and base are multiples of the pointer size cannot split a pointer; and the
private local shortcut needs only the cells that may hold the local's address
to be complete. Each refinement would recover some of the five proofs.

With `Andersen` hints taken from `PointsTo`,
`tests/vereda/kinduction_heap_format_delayed.c` no longer prints "Deferring
inductive step while finite base unwinding remains", which main prints, with or
without this correction; the reachable error is still found, so the test now
checks only the verdict.

Follow-up issues: #15, #1440
