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

## Benchmark results (`no-data-race.prp`, 10 s cap, 20 workers)

Measured across all 445 `no-data-race.prp` tasks in `weaver`,
`goblint-regression`, and `pthread` on x86_64 Linux (Clang 23, Bitwuzla):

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

Follow-up issues: #15, #1440
