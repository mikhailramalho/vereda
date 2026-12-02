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
- Emits `make({Op::Add, t, t})` for coefficient `2` and leaves `Terms::shl`,
  `Terms::build(Op::Mul)`, and `Terms::arithmetic` untouched, preserving
  `signed_ranges`, `trailing_zeros`, and `struct_fields_vla_*`.

## Watch-list measurements (`tests/bench.py`, `cd080df7` vs head)

| Test | Walk s | Solve s | Wall s | Peak MB | Verdict |
| --- | ---: | ---: | ---: | ---: | --- |
| `esbmc/11_cars` | 0.04 -> 0.04 | 88.25 -> 30.54 | 88.40 -> 30.69 | 73 -> 68 | SUCCESSFUL (x0.35) |
| `esbmc/32_floppy` | 23.11 -> 23.12 | 74.98 -> 74.60 | 100.82 -> 100.40 | 1361 -> 1353 | FAILED (neutral) |

`esbmc/32_floppy` is neutral here once constant-operand sums skip `linear()`
(the separate constant-chain folding that affects `32_floppy` is tracked in
#704 / #707). Earlier measurement on `ca0e24d0` also checked
`esbmc-nonz3/33_s3_srvr_blast_04` (171.88 -> 173.37 s) and
`vereda/summary_count_accumulator_signed` (0.13 -> 0.13 s).

All 1,354 tests in `ctest -L vereda` pass (including the new
`vereda/linear_sums` unit test).

Follow-up issues: #696 (closes #536).
