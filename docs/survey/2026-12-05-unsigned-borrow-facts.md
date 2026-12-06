# Unsigned borrow from scoped ordering facts

Issue #368 now uses an existing path ordering fact to fold unsigned
subtraction overflow. After `assume(v <= u)`, the surviving C builtin
subtraction no longer leaves its contradictory borrow formula to the
solver. Ordinary verdicts are unchanged.

## Scoped equivalence

Unsigned borrow is exactly `u < v`, and also `!(v <= u)`. The term builder
stores Ult and Ule as distinct nodes. An initial Ult-only lookup worked
with a manually supplied truth callback but failed with the real encoder
facts learned from Ule; that incomplete intermediate is retained.

The final eight-line bridge asks internal `decided` for these two exact
equivalences before retaining the existing range fallback. It consumes
the current decision budget through `depth + 1`, rather than calling the
public entry point that resets it. No relation database, transitive
closure, or global path-dependent result cache is introduced. The
encoder already supplies a Boolean truth callback from its current Facts
and invalidates its assumed-value cache when the Facts snapshot changes.

The scoped unit covers 1, 8, 32, 64 and 128-bit operands, swapped/inverted
facts, the opposite ordering, signed facts and signed subtraction,
unrelated/no facts, restoration of parent Facts, and global-cache
independence. Its budget stress visits early distinct borrow leaves and
their comparison lookups, while remaining within 64 truth callbacks.
An earlier tail-only budget stress was strengthened before final runs.

## Exact-main correctness checks

Base: `25febe36d7aedef77d4ed599212eefa073e4e3b8`; LLVM 23.1.6,
GCC 15.2.0, RelWithDebInfo, the same configuration and dependency paths.
Only the term-builder source was restored to exact main for the baseline
build, then the candidate was restored and rebuilt. Baseline/head scoped
units use matching headers and libraries. Models are byte-identical.

The proper scoped unit aborts on main at its first safe-fact assertion
and passes on head. A C subtraction retains its result through a volatile
store. At both source data models, its base SMT assertion contains
`bvule(v,u)` and `bvusubo(u,v)`; head emits `(assert false)`. Dedicated
32/64-bit SMT regressions require that fold. Ten ordinary verdict controls
retain SUCCESSFUL or FAILED as appropriate, including scope joins and
signed/no-fact counterexamples.

- Focused arithmetic/known-fact coverage: 45 passed, one existing skip.
- Own suite: 1,976 passed, one existing skip, zero failures (108.19 s).
- Explicitly active imported assumed-loop sample: 64 passed (9.60 s).

The first C test incorrectly expected zero collected checks. The walker
retains a constant-false Check, so the corrected regression observes the
formula instead. That failed expectation log is excluded and retained.
A separate initial own-suite attempt failed only cwd-string comparisons
in the test harness because TMPDIR used a symlink alias. Canonical TMPDIR
fixed the environment; the complete suite was rerun. Neither correction
changed the eight-line product bridge.

## Paired screen

Correctness/build jobs finished before timing. Recorded cores 20-22 ran
at most three workers; each pair used one core and alternated build order.
Each execution had a 200 s wall cap, 6 GB address-space cap and 64 MiB
per-file cap. Source, unit, binary, model and configuration hashes were
frozen. The owned temporary build directory was selected before configure
and retained through a logical build-path symlink. Both filesystems
remained above the 6 GiB free-space floor at timing launches.

The historical 18 inputs retain their prior SV-Benchmarks hashes at
revision `f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25`. The first 17 use their
recorded data models and incremental unreach-call verification. Uthash
uses the historical default data model and `--unlimited-k-steps`.

All 18 completed with matching verdicts and no censored executions. CPU
totals were 1272.56 / 1279.40 s (base / head, +0.54%). The complete table
retains local increases as well as decreases.

| ID | CPU s, base/head | peak RSS MiB, base/head |
| --- | ---: | ---: |
| 1 | 98.71 / 96.52 | 770.7 / 768.7 |
| 2 | 88.98 / 90.47 | 772.7 / 769.4 |
| 3 | 91.73 / 90.27 | 763.3 / 761.6 |
| 4 | 97.35 / 97.79 | 792.1 / 794.7 |
| 5 | 105.71 / 106.14 | 271.3 / 273.1 |
| 6 | 103.03 / 102.87 | 305.2 / 313.0 |
| 7 | 100.84 / 101.11 | 234.4 / 236.8 |
| 8 | 102.40 / 101.58 | 888.3 / 872.3 |
| 9 | 1.27 / 1.43 | 138.4 / 137.7 |
| 10 | 0.92 / 0.96 | 129.3 / 129.3 |
| 11 | 113.08 / 113.35 | 277.0 / 259.3 |
| 12 | 11.72 / 11.67 | 224.7 / 209.3 |
| 13 | 100.43 / 102.30 | 677.9 / 688.9 |
| 14 | 9.69 / 9.62 | 161.6 / 167.6 |
| 15 | 83.50 / 84.17 | 309.3 / 309.0 |
| 16 | 6.99 / 7.19 | 133.0 / 132.9 |
| 17 | 78.42 / 78.67 | 735.0 / 734.3 |
| 18 | 77.79 / 83.29 | 515.0 / 518.7 |

IDs in table order:

```
1. combinations/Problem05_label40+token_ring.02.cil-1
2. combinations/Problem05_label41+token_ring.01.cil-1
3. combinations/Problem05_label44+token_ring.02.cil-1
4. combinations/Problem05_label47+token_ring.01.cil-1
5. combinations/gcd_1+newton_2_5
6. combinations/gcd_1+newton_3_5
7. combinations/gcd_2+newton_3_7
8. floats-nonlinear/coral-benchmark20
9. hardness/hardness_kloop_100_1loop_file-46
10. hardness/hardness_kloop_50_1loop_file-76
11. hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl
12. neural-networks/log_5_unsafe.c-amalgamation
13. neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation
14. neural-networks/softmax_7_unsafe.c-amalgamation
15. seq-pthread/cs_fib_longer-1
16. hardness/hardness_kloop_100_1loop_file-172
17. nla-digbench-scaling/fermat1-ll_valuebound20
18. uthash-2.0.2/uthash_SFH_test9-2
```

Eight arithmetic runtime pairs cover both source widths for the new
safe case, opposite and signed facts, the scope join, overflow builtins,
and existing safe/failing overflow path-fact fixtures. All runtime
verdicts match; CPU times are 0.11-0.16 s, too small to establish a speedup.
The initial case25 pair inherited `--dump-smt-only` and emitted no verdict.
Its raw rows are excluded from runtime conclusions. The corrected runtime
pair omitted that flag and completed SUCCESSFUL on both sides on core22.

Uthash is the only material initial CPU increase: 77.79 / 83.29 s
(+7.07%), with walk 2.856 / 3.137 s and solve 74.906 / 80.129 s. Its
head-first order was reversed on the same recorded core21. The repeat
completed SUCCESSFUL on both sides: CPU 80.47 / 79.94 s (-0.66%), wall
80.782 / 80.181 s, walk 2.953 / 2.929 s, solve 77.529 / 77.005 s. The
initial CPU increase did not reproduce.

Peak RSS in that repeat was 529356 / 560320 KiB, a 30.2 MiB (+5.85%)
increase; the initial pair was 527408 / 531100 KiB (+0.70%). Both
observations remain part of the result. The measurements do not establish
zero effect, a general throughput gain, or a cause for their variation.
No broader diagnostic matrix was run.

## Reproduction

All scripts retain exact commands, matching-build hashes, scoped-unit
fail/pass logs, formula logs, suite output, recorded cores and raw paired
CSV data. Representative commands, with the matching binary selected:

```sh
taskset -c 20-29 ctest --test-dir build -L vereda -j10
taskset -c 22 python3 vereda.py --bin "$HEAD" --clang "$CLANG" \
  tests/vereda/unsigned_borrow_path_smt.c -m64 --unwind 1 \
  --dump-smt-only
```

Follow-up issues: #894 (timing attribution remains separate).
