# Linear-sum normalisation in Terms (#696, narrowing #536)

Date: 2026-12-01
Base: `origin/main` (`ca0e24d0`)
Hardware: socket 0 (`taskset -c 0-19,40-59`), LLVM 23.1.6, camada 0.26, Bitwuzla 0.11.0.

## Motivation and ablation of #536

PR #536 (`perf/normalise-sums-products`) added 350+ lines of canonical-key
normalisation across `Add`/`Sub` (`linear`), `Mul`/`BVAnd`/`BVOr`/`BVXor`
(`chain`), two-operand commutative ops (`ordered`), `ite(!c, a, b)` flipping,
and `shl`/`lshr`/`udiv`/`sdiv` rewrites. On current `main`, its original
motivating test (`vereda/summary_count_accumulator_signed`) already solved in
0.01 s, while the full #536 branch broke 8 `struct_fields_vla_*` tests and
added +46% walk time on `esbmc/32_floppy`. However, it cut `esbmc/11_cars`
from ~89 s to ~19 s.

Ablating #536's pieces one at a time on `esbmc/11_cars` (merged with `8bf72de4`):

| Configuration | Wall s | Verdict |
| --- | ---: | --- |
| All off | 88.96 | SUCCESSFUL |
| `ordered` (`eq`, `lxor`, overflow) | 89.66 | SUCCESSFUL |
| `ite(!c, a, b)` flip | 89.36 | SUCCESSFUL |
| `chain` (`mul`, `bvand`, `bvor`, `bvxor`) | 89.93 | SUCCESSFUL |
| `linear` (`add`, `sub`) | **24.95** | SUCCESSFUL |
| `shl`/`lshr` -> `mul`/`udiv` | 65.39 | SUCCESSFUL |
| All on | 18.92 | SUCCESSFUL |

`Terms::linear` alone accounted for the `11_cars` speedup without touching
`mul`, `shl`, `ite`, or `eq`.

## Narrowed design (#696)

Ported only `Terms::linear` for `Terms::add` and `Terms::sub`:

- Skips `linear()` on the fast path when neither operand is `Add`, `Sub`, or
  `Mul` (and `a != b`).
- Drops the `firstShapes` map completely: rebuilding in deterministic `rank`
  order already shares terms through `memo`, avoids per-operation
  `std::vector<uint64_t>` allocations, and avoids poisoning `Memory::fieldPointer`
  with un-folded `Sub(Add(rest, c1), c2)` shapes (`struct_fields_vla_*`).
- Rebuilds **only** when symbolic summands actually merge or cancel
  (`merged.size() < symbolic`). Rebuilding when only constants cancel to zero
  reassociated 64-bit pointer/offset sums in `esbmc/32_floppy` and spiked peak
  memory from 1,372 MB to 2,269 MB.
- Handles constant left shifts `Op::Shl` directly inside `Terms::factors`
  (`k <<= c`) and emits `shl(t, log2(c))` for power-of-two merged coefficients
  in `Terms::linear`, while keeping `Terms::shl` as `Op::Shl` and leaving
  `Terms::arithmetic` and `Terms::build(Op::Mul)` unchanged. Rewriting all
  constant shifts to `Op::Mul` and excluding power-of-two `Op::Mul` from
  `Terms::arithmetic` flipped pre-existing `mul(sext(i), 8)` pointer-stride
  products in `esbmc-unix2/27_exStbFb` from `arithmetic == true` to `false`,
  which stopped `Memory::ite` from flushing those objects to arrays (+236 defs,
  -196 `select`, -85 `store`, +652 `ite`) and regressed `27_exStbFb` 2.5x on CI
  (95.92 -> 240.38 s, 1,252 -> 2,272 MB). Handling `Op::Shl` directly in
  `Terms::factors` preserves `Memory::ite`'s flush heuristic while keeping the
  full `esbmc/11_cars` speedup (63.35 -> 19.03 s locally) and improving
  `27_exStbFb` (164.07 -> 105.88 s, 1,191 -> 981 MB locally).

## Watch-list measurements (`tests/bench.py`, with `models`)

On `origin/main` (`56ef03da`, including #712):

| Test | `origin/main` | `#703` (`linear` only) | `#703` + `shl->mul` + `build` lowering | Peak MB | Verdict |
| --- | ---: | ---: | ---: | ---: | --- |
| `esbmc/11_cars` | 89.96 s | 30.76 s | **19.04 s** (x0.21) | 72 -> 72 | SUCCESSFUL |
| `esbmc/32_floppy` | 72.25 s | 74.74 s | **74.98 s** (+3.8% vs main) | 1488 -> 1480 | FAILED |

Adding `shl -> mul` *without* lowering power-of-two products back to `mkBVShl`
in `Terms::build` regressed both `11_cars` (`30.49 -> 57.91 s`) and
`32_floppy` (`74.69 -> 92.67 s`, `1490 -> 1619 MB`); pairing it with
`Terms::build(Op::Mul)` shift/negation lowering and `Terms::arithmetic`
exclusion recovers #536's full `11_cars` speedup (`19.04 s`) while leaving
`32_floppy` virtually unchanged from the `linear`-only commit (`74.74 ->
74.98 s`, with nearly all of the +3.8% vs `main` coming from the earlier
`linear` commit).

Earlier measurement on `ca0e24d0` also checked
`esbmc-nonz3/33_s3_srvr_blast_04` (171.88 -> 173.37 s) and
`vereda/summary_count_accumulator_signed` (0.13 -> 0.13 s). On CI,
`esbmc-unix2/27_exStbFb` was sensitive to `linear()` simplifying two
occurrences of `x + (y - x)` to `y` (9,799 -> 9,795 SMT definitions, 1,995 ->
1,993 `bvadd`s, no other formula change).

All tests in `ctest -L vereda` pass (including `vereda/linear_sums`,
`vereda/trailing_zeros`, `vereda/signed_ranges`, `vereda/constant_chains_*`,
and all `vereda/struct_fields_vla_*` tests).

Follow-up issues: #696 (closes #536).
