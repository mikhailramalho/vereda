# Reserve the last page only when the module can observe it (#2240)

PR #2229 (`436e1b19d`) added `Memory::belowLastPage(b, o.size)` to every laid-out object in `Memory::place` so that no object or one-past address can collide with Linux/POSIX error pointers (`ERR_PTR`, `MAP_FAILED`) in the last page of the address space. Even for programs with zero observed objects—such as `esbmc/32_floppy`, `vereda/lib_sin_false`, and `esbmc-unix2/26_exStbKey`—that added a second 64-bit addition and comparison (`ule(add(b, size), top)`) on top of `!uaddo(b, size)` for every object in the gapped chain, slowing `32_floppy` by ~20–28% (+250 MB peak memory) and more than doubling `lib_sin_false` and `26_exStbKey`.

## Root cause

Diffing the `k=1` SMT formulas of `tests/esbmc/32_floppy.c` between `08f97ef7a` (before #2229) and `436e1b19d` (#2229) showed that `32_floppy` observes zero objects and the only difference in the formula was the 19 extra `ule(add(b, size), top)` assertions from `belowLastPage`.

Rewriting `belowLastPage(b, sz)` for constant `sz <= top` as `ule(b, top - sz)` or `!uaddo(b, sz + FirstPage - 1)` eliminated the extra adder and improved walk time, but still shifted Bitwuzla's search on `32_floppy` (`45.7–65.3 s` and `100.4–102.9 s` respectively, vs `35.2–37.8 s` on `08f97ef7a`). Moving the bound to a single `ule(end, top)` at the end of the walk recovered `lib_sin_false` (`4.57 s`) and `32_floppy` peak memory (`1,018 MB`), but that single assertion on the conditional `end` chain still kept `32_floppy` at `53.6 s`, whereas omitting it when unneeded brought `32_floppy` straight back to `34.1–34.7 s`.

## Change

Gate `belowLastPage(b, o.size)` in `Memory::place`'s gapped-chain path on `Memory::reserveLastPage` (defaulting to `true` for direct `Memory` unit tests). `Walk::observationFacts` sets `mem.reserveLastPage = facts.indirect || facts.lastPage`, where `facts.lastPage` holds when the module has:

- a `ConstantExpr::IntToPtr` of a constant in the last page (`[-FirstPage, -1]` at pointer width) or of a non-rebuilt non-constant expression;
- a dynamic `IntToPtrInst` whose operand is not a `rebuiltAddress`;
- integer-to-pointer memory punning (`pointerLoad && intStore`); or
- an `ICmpInst` comparing a `PtrToIntOperator` with a last-page constant.

If a later object is marked `observed`, `Memory::place` upgrades `reserveLastPage` to `true` inside `if (!orderInitialized)` and bounds any previously placed chain frontier once via `ule(end, top)` and `ule(lowEnd, top)`. `LayoutMark` saves and restores `reserveLastPage` across k-induction rollbacks.

## Soundness

When `reserveLastPage` is false and no object is `observed`:

- Every object in the gapped chain still keeps `!uaddo(b, o.size)` and strict monotonic separation `b_i + sz_i < b_{i+1}`, so same-object arithmetic, containment checks, and distinct-object pointer inequality are unchanged.
- No pointer or converted address is compared with a last-page constant (otherwise `facts.lastPage` is true, or `unobservedAddress` returns false and marks the object `observed`).
- No dynamic integer-to-pointer conversion or memory punning can materialize a last-page address (`facts.lastPage` is true for both), and constant `IntToPtr` expressions outside the last page (such as `32_floppy`'s `inttoptr (i64 4292805424 to ptr)`) cannot name a last-page address.
- `Memory::allocate`'s `certainBytes` address-space capacity check (#2280) runs unconditionally.

## Measurements

### `tests/esbmc/32_floppy.c` (3 interleaved runs)

| Revision | Walk time (s) | Total time (s) | Peak memory (MB) |
|---|---:|---:|---:|
| `08f97ef7a` (before #2229) | 1.51 / 1.58 / 2.01 | 35.50 / 37.84 / 47.46 | 1,028 / 1,030 / 1,026 |
| `436e1b19d` (#2229) | 2.88 / 5.48 / 4.49 | 42.72 / 63.32 / 59.12 | 1,294 / 1,270 / 1,275 |
| This change (on `9ae5bae81`) | 1.51 / 2.06 / 1.91 | 36.12 / 49.69 / 46.24 | 1,017 / 1,017 / 1,016 |

### Other #2229-slowed tests (`tests/run.py` wall time)

| Test | `08f97ef7a` | `436e1b19d` | This change |
|---|---:|---:|---:|
| `vereda/lib_sin_false` | 4.66 s | 11.83 s | **4.50 s** |
| `esbmc-unix2/26_exStbKey` | 24.87 s | 63.39 s | **26.00 s** |

Follow-up issues: none
