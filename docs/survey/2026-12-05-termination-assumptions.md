# Verifier assumptions in termination proofs

The existing even-step loop in issue #361 now returns TRUE at both data
models. Its dominating `__VERIFIER_assume(n >= 0 && n % 2 == 0)` makes
the loop finite, but the original SCEV analysis returned UNKNOWN.

## Proof boundary

The original reachable functions are audited before any optimization.
Original LLVM assumptions, recursion, indirect control, callbacks and
other existing refusals remain evidence against a proof. Exact bodyless
direct C calls of `void __VERIFIER_assume(int)` are supported; bundles,
mismatched signatures and indirect forms are refused. No reachable
supported call means no module clone.

A private module copy translates each supported call to
`llvm.assume(argument != 0)`. SimplifyCFG followed by InstCombine exposes
the short-circuit predicate. Fresh SCEV analyses then use only the
unconditional symbolic maximum backedge count. The original fixture gets
`n /u 2`; translating the call without simplifying its PHI did not produce
an unconditional count. No predicated count is accepted.

The walker continues to use the original module. A failed proof or
original refusal uses the original counting path, preserving its
inclusive-bound rewrites and diagnostic ordering. Conditional assumptions
that do not dominate a loop and facts hidden in a callee remain UNKNOWN.
An infeasible verifier assumption blocks the admitted execution and is
distinct from an original C/LLVM assumption.

## Correctness evidence

Base: `25febe36d7aedef77d4ed599212eefa073e4e3b8`. LLVM 23.1.6,
GCC 15.2.0, RelWithDebInfo, identical configuration, libraries and models.
The baseline was built by restoring only the exact-main termination
source, saving its binary, then restoring and rebuilding the candidate.
All source and binary/model hashes were frozen before timing.

- Focused termination and deep-analysis tests: 42 passed.
- Own suite: 1,977 passed, one existing skip, zero failures (105.55 s).
- Active imported assumed-loop sample: 64 passed (10.61 s).
- The 542 selected imported termination/invariant tests all skipped;
  they provide no correctness evidence.
- The original and nested assumption fixtures change UNKNOWN to TRUE
  at 32 and 64 bits. Ten control configurations retain their verdicts.
- Direct analysis tests cover original LLVM assumptions, recursion,
  callbacks, malformed/bundled/indirect calls, unconditional counting,
  proof-copy non-mutation and original fallback rewriting.

The first baseline front-end attempts lacked a saved clang path and
refused host clang 20 before verification. Those logs were excluded and
retained; corrected runs explicitly selected matching clang 23 on both
sides. An initial focused diagnostic-order failure was corrected before
the final build and suites.

## Paired measurements

No correctness/build jobs overlapped timing. Three workers used recorded
cores 20-22; each pair used one core, alternating build order. Each run
had a 200 s wall cap, 6 GB address-space cap and 64 MiB per-file cap.
The historical 18 inputs match the prior fixture hashes at SV-Benchmarks
revision `f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25`. The first 17 use their
recorded data models and the unreach-call property with incremental BMC;
uthash uses the historical default model and `--unlimited-k-steps`.

All 18 pairs completed with matching verdicts, without censored rows.
CPU totals were 1277.56 / 1286.89 s (base / head, +0.73%). The table
retains each observed pair rather than interpreting the aggregate alone.

| ID | CPU s, base/head | peak RSS MiB, base/head |
| --- | ---: | ---: |
| 1 | 99.79 / 96.27 | 752.5 / 784.4 |
| 2 | 89.55 / 92.92 | 772.4 / 788.2 |
| 3 | 93.71 / 91.25 | 771.0 / 760.8 |
| 4 | 97.45 / 98.09 | 799.9 / 814.9 |
| 5 | 105.84 / 105.91 | 309.8 / 311.5 |
| 6 | 102.60 / 102.80 | 314.0 / 314.7 |
| 7 | 100.69 / 101.48 | 234.0 / 238.3 |
| 8 | 102.26 / 102.24 | 889.9 / 892.0 |
| 9 | 1.38 / 1.37 | 138.4 / 138.4 |
| 10 | 0.93 / 0.92 | 129.3 / 129.3 |
| 11 | 113.11 / 113.71 | 262.4 / 274.3 |
| 12 | 11.73 / 11.76 | 222.2 / 223.6 |
| 13 | 101.03 / 101.72 | 686.8 / 687.5 |
| 14 | 9.73 / 9.60 | 172.0 / 171.7 |
| 15 | 83.60 / 84.37 | 309.7 / 309.4 |
| 16 | 7.08 / 7.23 | 133.0 / 133.0 |
| 17 | 78.90 / 78.70 | 757.3 / 738.5 |
| 18 | 78.18 / 86.55 | 518.5 / 514.1 |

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

Seven termination watchlist pairs cover the original fixture at both
widths, nested assumptions, non-dominating and called assumptions, a
guarded inclusive bound, and recursive walk fallback. Intended verdicts
hold; three pairs improve UNKNOWN to TRUE. CPU times are 0.12-0.13 s,
too small to establish a clone-cost or throughput improvement.

Uthash is the only initial CPU increase above 5%: 78.18 / 86.55 s
(+10.7%), with walk 2.884 / 3.167 s and solve 75.282 / 83.345 s. The
reverse-order repeat on the same recorded core 21 completed SUCCESSFUL
on both sides: CPU 78.60 / 81.57 s (+3.78%), wall 78.883 / 81.886 s,
RSS 509.4 / 516.1 MiB, walk 2.907 / 2.952 s, and solve
75.695 / 78.626 s. The increase repeats at a smaller amplitude; this is
not evidence of zero effect or an attribution to host noise.

All 18 actual post-loader IR streams are byte-identical after excluding
only the temporary ModuleID line. This supports semantic stability on
those inputs and does not clear the observed timing increase. No further
solver tracing or diagnostic matrix was run. Timing attribution remains
separate from the correctness proof.

## Reproduction and artifact integrity

The bounded local scripts preserve complete commands, output, input and
binary/model hashes, configuration, recorded cores and paired CSV rows.
Representative commands, with BASE and HEAD selecting the matching
binary/model directories:

```sh
taskset -c 20-29 ctest --test-dir build -L vereda -j10
taskset -c 21 python3 vereda.py --bin "$HEAD" --clang "$CLANG" \
  tests/vereda/termination_assume_unknown.c -m64 \
  --property termination --unwind 3
```

The inactive 3.9 GiB build was moved to an owned temporary-filesystem
directory and retained through its original logical build-path symlink
before timing. All 238 regular-file/symlink entries were hash-verified.
The move used copy2 to preserve modes; the pre-move inventory did not
independently record mode bits. Both binaries are executable afterward.
No jobs ran during relocation and no source/binary swaps followed it.
Both filesystems retained at least 6 GiB free at each timing launch.

Follow-up issues: #894 (unresolved identical-query timing attribution).
