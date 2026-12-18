# Allowing ordinary objects to precede the first laid-out base (#2216)

Found by `tests/metamorphic.py` (`dead-used` transform) on `esbmc/github_1539`,
`esbmc/github_1539_2`, and `esbmc/function_address_signal_sentinels_fail`, and
reproduced on `main` (`46e55942b`) both with `__attribute__((used))` and with
plain live objects.

## Root cause

Two effects combined to turn `VERIFICATION FAILED` into a wrong
`VERIFICATION SUCCESSFUL` on constant-address equality checks at `0x1000`
(`4096`):

1. **`@llvm.compiler.used` eagerly laid out unused symbols.** PR #2210
   excluded private `GlobalVariable`s retained solely by `@llvm.compiler.used`
   from `exposed()`, but left private `Function`s exposed. In addition,
   `Memory::initialise` still called `storeConstant` on `@llvm.compiler.used`,
   which evaluated the pointer entries' bases and eagerly ran `ensureLayout` on
   retained dead functions and globals before `main` started.
2. **Single increasing ordinary layout chain.** `Memory::place` constrained all
   ordinary objects (`Static`, `Stack`, `Code`, and high `Heap`) into one
   increasing sequence starting strictly above `FirstPage - 1` (`4095`). Only
   the very first object laid out could reside at `0x1000`; every later object
   was forced strictly above `4096 + sum(size_i + 1)`. That made
   `assert(pb != (int *)0x1000)` and `assert(f2 != (void (*)(int))4096)`
   unsatisfiable whenever another object was laid out first, and also made
   `assert((uintptr_t)&a < (uintptr_t)&b)` unsoundly pass.

## Design and alternatives measured

1. **Compiler retention cleanup (always on):** extend the `@llvm.compiler.used`
   check in `Walk::exposed` (`src/walker/walker.cpp`) from `GlobalVariable` to
   `GlobalObject`, and skip `storeConstant` in `Memory::initialise`
   (`src/memory/memory.cpp`) for an unused appending `@llvm.compiler.used`
   global in section `llvm.metadata`.
2. **Single early ordinary slot below `firstHigh` (gated on address
   observation):** when `Memory::flexibleOrder` is enabled, any single exposed
   ordinary object (`>= FirstPage`) may occupy an early slot strictly below
   `firstHigh` (`4095 < b`, `b + size < firstHigh`, and `b > lowEnd` when low
   heap objects exist), tracked by one boolean `earlyTaken` and a lightweight
   list of `(inEarly, base)` pairs consulted only by crossing low heap
   allocations. Conditional updates to `end` are pinned to a fresh symbol so
   `Terms::ult` does not lift later layout inequalities through an `O(N)`-deep
   `ite` chain.
   `flexibleOrder` is enabled statically when the module contains `inttoptr`,
   `ptrtoint`, ordered pointer `icmp`, inline assembly, `vereda.address-compares`,
   or direct pointer/integer memory punning (ignoring pure struct-copy load/store
   pairs), and dynamically whenever `Memory::fromAddress` runs.

Three design iterations were measured on cores 0–9 against `main` (`46e55942b`):

| Test | `main` wall (peak MB) | Uncond. 2-chain (`ite` end) | Uncond. 2-chain (pinned) | Gated single early slot |
| --- | ---: | ---: | ---: | ---: |
| `vereda/sc_shared_heap_forward_safe` | 0.95 s (95 MB) | 1.43 s (114 MB) | 1.26 s (96 MB) | 0.94 s (94 MB) |
| `vereda/sc_shared_heap_forward_false` | 0.83 s (95 MB) | 1.35 s (114 MB) | 1.19 s (96 MB) | 0.79 s (94 MB) |
| `vereda/lib_sin_false` | 5.05 s (322 MB) | 14.32 s (364 MB) | 17.67 s (359 MB) | 4.76 s (322 MB) |
| `esbmc/32_floppy` | 40.31 s (1,027 MB) | 109.03 s (1,544 MB) | 43.05 s (1,543 MB) | 34.32 s (1,240 MB) |
| `esbmc/github_223` | 61.37 s (536 MB) | — | 68.79 s (516 MB) | 65.85 s (530 MB) |
| `esbmc-unix2/26_exStbKey` | 21.64 s (729 MB) | — | >50 s | 22.48 s (729 MB) |

- Unconditional 2-chain with `ite` frontier updates expanded `Terms::ult` via
  `lift()` across `O(N)` `ite` layers, slowing `32_floppy` walk time 6.3x
  (1.58 s to 10.00 s) and total time to 109 s.
- Pinning frontier updates recovered `32_floppy` solve time (38.6 s), while
  unconditional extra constraints still perturbed `lib_sin_false` (5.05 s to
  17.67 s) and `26_exStbKey` (21.64 s to >50 s), neither of which observes
  numeric addresses.
- Gating on `flexibleOrder` with a single early slot (no `earlyEnd#` symbols
  and no eager `firstEarly#` symbols) restores baseline performance on all
  address-agnostic benchmarks and improves `32_floppy` to 34.32 s (solve
  31.42 s vs 37.35 s).

## Soundness and limitations

With the single early slot, any exposed ordinary object can start at `0x1000`
(or any valid aligned address `>= 4096`) regardless of how many objects were
laid out before it, and any pair of exposed ordinary objects can appear in
either address order (`a < b` or `b < a`). Non-overlap, one-past-the-end
distinctness, `>= 4096` bounds on non-heap objects, signal sentinels (`1`,
`-1`), crossing low heap disjointness, and `reuseFreed` checks all hold. A
simultaneous reverse ordering of three or more ordinary objects
(`&c < &b && &b < &a`) remains excluded because only one early slot sits below
`firstHigh`.

Follow-up issues: #2228
