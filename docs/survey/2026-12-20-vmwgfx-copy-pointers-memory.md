# Walk memory on vmwgfx: lambda fallback for large constant copies/sets and factored provenance summaries

Base branch: `perf/vmwgfx-walk` (`988466664`).

## Root causes

Term-creation profiling on the `vmwgfx` SV-COMP tasks (`--unwind 1 --no-unwinding-assertions --property unreach-call`, 8 GiB address-space limit) exposed two quadratic/byte-unrolling blowups in `src/memory/memory.cpp`:

1. **Byte-by-byte unrolling of large constant `memcpy` / `memset` through symbolic pointers:**
   - Constant-size `Memory::copy(st, dst, src, n)` tried `copyArray` (which requires a constant `object(dst)`) and otherwise fell through to `writeBytes(st, dst, readBytes(st, src, n))` whenever `n <= MaxBytes` (1 MiB). On `vmwgfx`'s 16 KiB `llvm.memcpy` through a multi-arm symbolic pointer, this unrolled 16,384 byte stores across hundreds of pointer arms, generating 2.96M `Store` + 3.59M `Ite` terms on `ldv_main3` and 6.58M `Store` + 7.02M `Ite` terms (7.17 GB OOM) on `ldv_main2`.
   - Constant-size `Memory::set(st, p, byte, n)` had the same gap for `MinSeparate <= n <= MaxBytes` (e.g., `ldv_main3`'s 134 KiB `llvm.memset`).
   - Meanwhile, symbolic-size `Memory::copy` and `Memory::set` already handled arbitrary symbolic pointers in O(1) terms via `Memory::writeRange`.

2. **Cartesian `sources × dests` explosion in `writeRange` and `Memory::pointers`:**
   - In `Memory::writeRange`, copying into shared memory expanded `for (e : from) for (to : objs)` into `|sources| × |dests|` individual `ProvEdge` entries (up to ~40,000 per copy on `vmwgfx`).
   - In `Memory::pointers`, `WalkKey{array, source, dest, byOffset}` then walked the same underlying provenance array once per `(source, dest)` pair, exploding `parents`/`terms` to tens of millions of entries and causing a 6.77 GB OOM inside a single `Memory::pointers` call on `ldv-linux-3.7.3/main3_drivers-gpu-drm-vmwgfx-vmwgfx-ko--32_7a--linux-3.5`.

## Changes

1. **`writeRange` fallback for constant-size `Memory::copy` and `Memory::set` (`src/memory/memory.cpp`):** For `n >= MinSeparate`, when `copyArray` / `fillObject` / `fillRange` cannot apply, try `writeRange` with `t.bv(n, ptrBits)` before falling back to byte-by-byte `writeBytes` / `setBytes`.
2. **Factored `ProvCopy` and bottom-up memoized `Memory::pointers` (`src/memory/memory.{h,cpp}`):**
   - Stored many-to-many copy provenance in `ProvEntry::copies` as `ProvCopy{sources, dests}` instead of `|sources| × |dests|` `ProvEdge`s (and updated `collectCandidates` to traverse `copies`).
   - Rewrote `Memory::pointers` to summarize each `(array, byOffset)` at most once bottom-up, merging each `ProvCopy`'s `sources` once into a `PointerBag` and distributing it to `dests`.

## Measurements

Measured on `ldv-linux-3.4-simple/32_7_cilled_const_ok_linux-32_1-drivers--gpu--drm--vmwgfx--vmwgfx.ko-ldv_main3_sequence_infinite_withcheck_stateful.cil.out.c` (`--unwind 1 --no-unwinding-assertions --dump-smt-only --property unreach-call`, 8 GiB AS limit, 8 reserved CPUs):

| Variant | Walk time (s) | Walk peak RSS (MB) | Total peak RSS (MB) | `formula.smt2` | Checks / symbols |
|---|---:|---:|---:|---:|---|
| `origin/main` (`249c917c`) | 78.2 | 4291 | 5835 | 452 MB | 1 / 1069 |
| `perf/vmwgfx-walk` (`988466664`) | 50.7 | 4561 | 5701 | 452 MB | 1 / 1069 |
| This PR | **18.8** | **1807** | **2217** | **72 MB** | 1 / 1069 |

Other `vmwgfx` tasks under the same 8 GiB limit (90 s cap):

- `ldv-linux-3.7.3/main3_drivers-gpu-drm-vmwgfx-vmwgfx-ko--32_7a--linux-3.5`: no longer OOMs at 6.77 GB in `Memory::pointers`; walks cleanly past it (~2M terms).
- `ldv-consumption/...vmwgfx.ko-ldv_main2_sequence_infinite_withcheck_stateful`: no longer OOMs at 7.17 GB from 6.5M `Store`/`Ite` terms; still times out at 90 s due to ~2.5M `And` + ~2.4M `Or` guard terms (remaining work under #2282).

## Verification

- All C++ `unit` tests passed (`ctest -L unit`).
- 402/402 targeted `vereda` tests (`opaque_escape`, `havoc`, `provenance`, `leak`, `memcpy`, `memset`, `memmove`, `copy_array`) passed.

Follow-up issues: #2282
