# Algebraic term identities in `Terms` (2026-12-06)

Added four groups of zero-allocation local algebraic simplifications in `src/encode/terms.cpp`:

- **Bitwise complement, absorption, and cancellation** in `bvand`, `bvor`, and `bvxor`:
  `x & ~x -> 0`, `x & (x | y) -> x`, `x | ~x -> ~0`, `x | (x & y) -> x`, `x ^ ~x -> ~0`, and
  `x ^ (x ^ y) -> y` in all operand orders.
- **Boundary bit-vector inequalities to equalities** in `ult`, `ule`, `slt`, and `sle`:
  `ult(x, 1) -> eq(x, 0)`, `ult(~0 - 1, x) -> eq(x, ~0)`, `ule(x, 0) -> eq(x, 0)`,
  `ule(~0, x) -> eq(x, ~0)`, `slt(x, smin + 1) -> eq(x, smin)`,
  `slt(smax - 1, x) -> eq(x, smax)`, `sle(x, smin) -> eq(x, smin)`, and
  `sle(smax, x) -> eq(x, smax)`.
- **Symmetric `land` `settles` checks**: checks `settles` when `rhs` is `Or` or `rhs` settles
  `lhs`, matching the existing `lhs` checks.
- **Overflow predicate identities** in `uaddo`, `saddo`, `usubo`, `ssubo`, `umulo`, and `smulo`:
  adding zero, subtracting zero or self, and multiplying by zero or one (guarding `smulo(x, 1)`
  with `width() > 1`, because 1-bit signed `1` is `-1` and `(-1) * (-1)` overflows) fold to
  `false`.

All identities are verified structurally and with Bitwuzla equivalence across widths 1, 8, 32, and
64 in `tests/terms_identities.cpp` (`vereda/terms_identities`).

## Side-by-side measurements against `main` (`4abdd3d1`)

Measured on cores `0-19` with `taskset`, comparing `main` and the branch side by side:

| Benchmark | `main` time | Branch time | Delta | `main` peak | Branch peak | Verdict |
|---|---:|---:|---:|---:|---:|---|
| `esbmc-nonz3/33_s3_srvr_blast_04` | 188.18 s | 188.78 s | +0.3% | 1,270 MB | 1,263 MB | FAILED |
| `esbmc/32_floppy` | 112.01 s | 110.61 s | -1.2% | 1,494 MB | 1,473 MB | FAILED |
| `esbmc-unix2/27_exStbFb` | 83.89 s | 87.19 s | +3.9% | 791 MB | 799 MB | FAILED |
| `combinations/Problem05_label40` | 98.40 s | 105.71 s | +7.4% | 825 MB | 783 MB | FAILED |
| `combinations/Problem05_label41` | 102.80 s | 103.30 s | +0.5% | 827 MB | 823 MB | FAILED |
| `floats-nonlinear/coral-benchmark20` | 112.81 s | 111.91 s | -0.8% | 873 MB | 871 MB | FAILED |
| `hardware-verification-bv/btor2c` | 121.92 s | 122.42 s | +0.4% | 295 MB | 285 MB | FAILED |
| `nla-digbench-scaling/fermat1` | 86.69 s | 85.19 s | -1.7% | 630 MB | 631 MB | SUCCESSFUL |
| `neural-networks/softmax_7` | 11.32 s | 11.52 s | +1.8% | 165 MB | 161 MB | FAILED |
| `hardness/hardness_kloop_50_1loop_file-76` | 1.21 s | 1.21 s | 0.0% | 128 MB | 127 MB | SUCCESSFUL |
| `hardness/hardness_kloop_100_1loop_file-172` | 10.42 s | 10.42 s | 0.0% | 135 MB | 130 MB | SUCCESSFUL |

## Not adopted: constant-arm Boolean `ite` reduction

We also evaluated reducing constant-arm Boolean `ite` in `Terms::ite`:
`ite(c, true, b) -> lor(c, b)` (A), `ite(c, false, b) -> land(!c, b)` (B),
`ite(c, a, true) -> lor(!c, a)` (C), and `ite(c, a, false) -> land(c, a)` (D).

Per-rule ablation on `esbmc-unix2/27_exStbFb` (`k=8`, 55 checks):

| Variant | Wall | `k=8` solve | Peak RSS |
|---|---:|---:|---:|
| None | 85.98 s | 82.54 s | 801 MB |
| A (`ite(c, true, b)`) | 70.87 s | 67.39 s | 854 MB |
| B (`ite(c, false, b)`) | 63.86 s | 60.02 s | 800 MB |
| C (`ite(c, a, true)`) | 222.20 s | 218.40 s | 1,513 MB |
| D (`ite(c, a, false)`) | 83.18 s | 79.63 s | 888 MB |

Diffing the `k=8` SMT dumps of `None` vs `C` showed the entire 1.8 MB formula was identical except
for 40 `isspace(ch)` checks turning `(ite (not (= ch #x20)) Y true)` into `(or (= ch #x20) Y)`
(`-40 ite`, `-40 not`, `+40 or`, `-337 bytes`). Both `Terms` (`alternatives`, `literals`, `narrow`)
and Bitwuzla's rewriter already handle constant-arm Boolean `ite` directly, so rewriting them
eagerly does not shrink the solver's post-rewrite AIG; it only perturbs Bitwuzla's term-creation
order and CNF variable ordering, causing large bidirectional SAT-search swings (including +10.9% on
`seq-pthread/cs_fib_longer-1.i` even with only A, B, and D enabled). Because the effect is pure
SAT-search variance rather than a structural simplification, all four constant-arm Boolean `ite`
rules were omitted.
