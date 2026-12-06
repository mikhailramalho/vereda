# Enable Bitwuzla variable-substitution normalization for disequalities and BV inequalities

Date: 2026-12-06
Base: `origin/main` (`4abdd3d1`)
Hardware: CPUs 0–19 (`taskset -c 0-19`), LLVM 23.1.6, camada 0.27, Bitwuzla, mimalloc 3.7.0.

## Motivation

`stats.py` identified three tests over 100 s in the regression suite:
`esbmc-nonz3/33_s3_srvr_blast_04` (216.12 s), `esbmc/32_floppy` (135.09 s), and
`esbmc-unix2/27_exStbFb` (112.56 s). Screening Bitwuzla preprocessing and solver
options showed that enabling `BITWUZLA_OPT_PP_VARIABLE_SUBST_NORM_DISEQ` and
`BITWUZLA_OPT_PP_VARIABLE_SUBST_NORM_BV_INEQ` (both off by default) improves all
three >100 s tests while staying well within a 10% memory budget.

## Measurements on the three >100 s regression tests

| Test | Baseline (`4abdd3d1`) | Candidate (`PPNORM`) | Delta | Peak MB |
| --- | ---: | ---: | ---: | --- |
| `esbmc-nonz3/33_s3_srvr_blast_04` | 191.9 s | **179.6 s** | -12.3 s (-6.4%) | 1,269 → 1,264 |
| `esbmc/32_floppy` | 112.1 s | **105.8 s** | -6.3 s (-5.6%) | 1,477 → 1,481 |
| `esbmc-unix2/27_exStbFb` | 87.9 s | **78.3 s** | -9.6 s (-10.9%) | 804 → 844 (+5.0%) |
| **Total** | **391.9 s** | **363.7 s** | **-28.2 s (-7.2%)** | max +5.0% |

## Measurements on the 18 SV-COMP tracking benchmarks

Run with `unreach-call.prp`, `-m32` (LP64 for `btor2c`), 180 s timeout, 6 GiB
address-space limit. Both builds solve the same 15 tasks with identical verdicts
and time out on the same 3 (`Problem05_label40`, `gcd_2+newton_3_7`,
`poly_8_8_8_thresh_3_unsafe`).

| # | Benchmark | Baseline | Candidate | Delta | Peak MB |
| ---: | --- | ---: | ---: | ---: | --- |
| 2 | `combinations/Problem05_label41+token_ring.01.cil-1.c` | 151.39 s | **146.81 s** | -4.58 s | 826 → 812 |
| 3 | `combinations/Problem05_label44+token_ring.02.cil-1.c` | 93.64 s | **91.75 s** | -1.89 s | 764 → 762 |
| 4 | `combinations/Problem05_label47+token_ring.01.cil-1.c` | 110.14 s | **107.82 s** | -2.32 s | 844 → 836 |
| 5 | `combinations/gcd_1+newton_2_5.i` | 59.69 s | **58.68 s** | -1.01 s | 172 → 177 |
| 6 | `combinations/gcd_1+newton_3_5.i` | 52.52 s | **51.47 s** | -1.05 s | 205 → 190 |
| 8 | `floats-nonlinear/coral-benchmark20.c` | 167.75 s | **165.01 s** | -2.74 s | 817 → 820 |
| 9 | `hardness/hardness_kloop_100_1loop_file-46.i` | 2.42 s | 2.56 s | +0.14 s | 122 → 114 |
| 10 | `hardness/hardness_kloop_50_1loop_file-76.i` | 2.18 s | **2.01 s** | -0.17 s | 128 → 126 |
| 11 | `hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl.c` | 147.02 s | **143.93 s** | -3.09 s | 282 → 289 |
| 12 | `neural-networks/log_5_unsafe.c-amalgamation.i` | 8.30 s | **7.87 s** | -0.43 s | 166 → 164 |
| 14 | `neural-networks/softmax_7_unsafe.c-amalgamation.i` | 21.60 s | **21.45 s** | -0.15 s | 164 → 164 |
| 15 | `seq-pthread/cs_fib_longer-1.i` | 84.15 s | 98.15 s | +14.00 s | 306 → 303 |
| 16 | `hardness/hardness_kloop_100_1loop_file-172.i` | 9.25 s | 9.39 s | +0.14 s | 132 → 125 |
| 17 | `nla-digbench-scaling/fermat1-ll_valuebound20.c` | 104.65 s | 107.54 s | +2.89 s | 632 → 637 |
| 18 | `uthash-2.0.2/uthash_SFH_test9-2.i` | 34.02 s | 41.70 s | +7.68 s | 268 → 252 |

## Rejected alternatives from the same screen

- `#848` + `#689` conditional-array flush on `ite(c, obj, 0)` multi-byte stores:
  regressed all three (`33_s3`: 211.0 s, `32_floppy`: 147.7 s, `27_exStbFb`: 138.7 s).
- `BITWUZLA_OPT_BV_SOLVER = "preprop"`: regressed `32_floppy` walk (41.3 → 107.3 s)
  and `27_exStbFb`.
- `BITWUZLA_OPT_ABSTRACTION = 0`: improved `27_exStbFb` (87.9 → 76.0 s) but
  regressed `32_floppy` (112.1 → 145.8 s, +21% memory).
- Splitting top-level `Or` disjuncts on unwinding assertions in `decide()`:
  regressed `33_s3_srvr_blast_04` (191.9 → 245.5 s) because skipping full
  bit-blasting at `k=6` pushed work onto `k=7` (30.9 → 95.6 s).
- `bv-cnf-scope = adaptive` globally: cut `32_floppy` to 81.7–82.5 s (-27%, +7.5%
  memory) by popping `single()`'s throwaway assumption clauses, but slowed
  incremental `33_s3_srvr_blast_04` (191.9 → 250.5 s). Using `adaptive` at `k=1`
  and calling `renew()` to promote to `permanent` at `k=2` dropped `k=1`'s learned
  clauses and regressed `hardness_kloop_100_1loop_file-46.i` (2.42 → 54.27 s) and
  several `Problem05` / `btor2c` benchmarks.
