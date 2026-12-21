# Recovering the vmwgfx walk cost from observed-object recovery (#2229, #2264)

PR #2229 (`436e1b19d`) added ~18 s of walk time and ~1.6 GB of walk peak memory on the 32-bit `vmwgfx` `ldv_main3` reachability task (`--unwind 1 --no-unwinding-assertions -m32`). Profiling and term/assertion counts traced almost the entire cost to `Memory::fromAddress` rather than `Memory::place`.

## Where the cost came from

On `vmwgfx` `ldv_main3` (`-m32`, 732 objects, 362 exposed, 311 observed because the module contains 2,872 `ptrtoint`, 2,877 `inttoptr`, and 48 inline assembly instructions; 1,963 `fromAddress` loop calls, 710,820 loop iterations, 609,280 observed iterations):

1. **`freshOwners` in `Memory::fromAddress`:** `origin/main` (`5322ce17d`, with `#2229`) emitted 765,201 `(assert ...)` statements compared to 43,048 on `08f97ef7a` (before `#2229`). Of the 722,153 extra assertions, **710,450 (98.4%)** were `freshAddressOwner` implications added once per `(address, exposed object)` pair whenever `!orderRuns.empty()`. Removing `freshOwners` alone dropped `formula.smt2` from 567 MB to 494 MB and `--dump-smt-only` peak memory from 8,296 MB to 7,177 MB, while walk peak memory only moved from 5,919 MB to 5,770 MB.
2. **`onePast` and `observedBase` in `Memory::fromAddress`:** Counting `Terms` entries per site showed `place` (`orderRuns`, `orderPending`, `gap`, `separate`) created only 158,603 terms (1.2% of 13.15M total terms) and `Memory::equal`'s boundary check created 1,974 terms (0.015%), whereas the `onePast` / `observedBase` / `choose` chain inside `Memory::fromAddress` created **3,465,610 terms (26.3% of all terms created in the entire walk)**—building `a == o.base + o.size`, `a == o.base`, `observedBase`, and `choose` on every one of the 609,280 observed `(a, id)` iterations, even before checking whether `matchedInside` was entailed.

## Changes

- **Remove `freshOwners` from `Memory::fromAddress`.** `Memory::place` already enforces full pairwise disjointness across `orderPending`, `orderRuns`, and `gap`, so `freshOwners` was redundant. Worse, because `freshWithin` included one-past, asserting `freshOwners[a] == id` for every object containing `a` contradicted one-past adjacency (`o1.base + o1.size == o2.base`) between two observed objects once `orderRuns` was non-empty.
- **Replace the per-object `observedBase` chain with a lazy `obsBaseOwner` array.** For the common `!addressExists` path, `Memory::observedBases()` maintains a `constArray(0)` map from `BV(ptrBits)` to `BV(ObjBits)` updated incrementally once per exposed, observed, non-`possiblyFreed` object (`store(obsBaseOwner, o.base, ite(o.exists, id, select(obsBaseOwner, o.base)))`). Each `fromAddress(a)` lookup runs the pre-#2229 loop without `onePast`, `observedBase`, or `choose`, and performs a single `select(obsBaseOwner, a)` afterwards: if nonzero, that live observed object starts at `a` and overrides `(obj, selectedBase)` to `(cand, a)`. `obsBaseOwner` is invalidated on `rollbackLayout`, `rollbackObjects`, and whenever an observed object becomes `possiblyFreed`.
- **Defer `onePast` on the `matchedInside` early exit.** Only build `onePast` when `wins(id)` and `matchedInside` is already true or entailed.

## Soundness

Every object that can be the target of an integer-to-pointer decode (`o.exposed`) is still covered identically; `obsBaseOwner` depends only on global `o.base`, `o.exists`, `o.exposed`, `o.observed`, and `o.possiblyFreed`, never on path facts (`known`). When `o.exists` is false on a path, `ite(o.exists, id, select(obsBaseOwner, o.base))` preserves the prior entry so an unconstrained non-existent base never clobbers an existing object's entry. Because all live non-freed objects have disjoint bases, `select(obsBaseOwner, a)` is nonzero iff `a` equals the base of a unique live, existing, non-freed, exposed, observed object `cand`, which by PNVI-ae-udi beats any observed object whose one-past address also equals `a`, regardless of object ID order. When `select(obsBaseOwner, a) == 0`, no such object starts at `a`, so the pre-#2229 loop gives the exact result. Memtrack reachability (`heaps`) still uses `inside`, and the `addressExists` path retains the per-object `observedBase` fallback.

## Measurements

### `vmwgfx` `ldv_main3` (`-m32`, `--unwind 1 --no-unwinding-assertions`, `unreach-call.prp`, 16 GB AS limit)

Two paired runs each (1 check, 745 symbols):

| Revision | Walk time (s) | Walk peak memory (MB) |
|---|---:|---:|
| `08f97ef7a` (before #2229) | 87.2 / 96.5 | 4,186 / 4,191 |
| `436e1b19d` (#2229) | 76.3 | 5,802 |
| This change (on `5322ce17d`) | 43.6 / 45.2 | 4,082 / 4,079 |

Direct IR `--dump-smt-only` comparison (1 check, 1,074 symbols):

| Revision | Walk time (s) | Walk peak (MB) | `onePastTerms` | `(assert ...)` | `formula.smt2` |
|---|---:|---:|---:|---:|---:|
| `08f97ef7a` (before #2229) | 61.8 | 4,224 | 0 | 43,048 | 440 MB |
| `5322ce17d` (main) | 59.7 | 5,919 | 3,465,610 | 765,201 | 567 MB |
| This change | 47.4 | 4,294 | 11,473 | 54,751 | 448 MB |

### Bench tests slowed by #2229

Single wall-clock runs via `tests/run.py`:

| Test | `08f97ef7a` | `436e1b19d` | This change | Why unchanged |
|---|---:|---:|---:|---|
| `vereda/rust_string_vec_zeroed_assert` | 2.07 s | 3.51 s | 3.75 s | `fromAddress` not called; 32 observed objects in `orderPending` |
| `vereda/lib_sin_false` | 4.66 s | 11.83 s | 13.98 s | 0 observed objects; solver search shift from `belowLastPage` |
| `esbmc-unix2/26_exStbKey` | 24.87 s | 63.39 s | 81.71 s | 0 observed objects; solver variance from `belowLastPage` |

Follow-up issues: none
