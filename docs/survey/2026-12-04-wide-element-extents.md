# Wide element extents before byte conversion

Issue #887 concerns counts whose requested wide-character extent cannot fit
an addressable object. Multiplying such a count by sizeof(wchar_t) wraps in
size_t, so the byte engine could see a zero or small access instead. The
multiplication is defined unsigned arithmetic; the invalid operation is the
original memory access extent.

The models check n <= SIZE_MAX / sizeof(wchar_t) before conversion in wmemcpy,
wmemmove and wcpncpy. Existing wcsncpy delegation and checked wrappers inherit
the check. An internal boolean helper records the existing MemcpyBounds or
MemsetBounds property under the ordinary access-check policy. It returns the
original execution guard, including when the property is filtered or pointer
checks are disabled. It neither assumes the extent fits nor reports arithmetic
overflow. Representable counts retain the existing byte engine.

The analysis whitelist treats a true check as harmless and otherwise uses the
existing counted-loop precondition policy. Termination analysis recognizes the
helper as having no memory effects. No memory engine or element loop was added.

## Correctness checks

The exact base is 25febe36d7aedef77d4ed599212eefa073e4e3b8. Both binaries use
LLVM 23.1.6 and the same build configuration. The exact base binary and models
were reused from the isolated #915 baseline checkout at that commit.

The complete own suite selected 2,003 tests: 2,002 passed and the existing
path_facts_late_branch known bug was skipped, with zero failures in 103.97 s.
All 39 focused configurations pass. They cover both pointer widths, ordinary
and checked copies, symbolic counts, loop summaries, exact and offset wrapped
extents, valid-memsafety, no-overflow filtering, disabled pointer checks,
reachability after filtered checks, small bounds, readonly and expired objects.
The exact baseline fails 25 focused expectations and passes 14 controls.

A stratified imported sample selected 934 tests: 458 passed, 476 were skipped,
and none failed, in 34.18 s. Native 64-bit and 32-bit defined-input controls
pass. They cover copy returns, overlap-safe move, zero counts, padding and
end-pointer results. Impossible
extents are not native equivalence tests: those programs violate the access
contract even if a particular libc wraps its internal byte count.

## Performance screen

The historical 18-case manifest uses SV-Benchmarks revision
f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25. It differs from the workflow pin
55691fcec091b80732d047a59aca1a37ac2453c8. Source hashes and property/model
choices are retained with the validation evidence.

Each pair alternates base/head order on one assigned CPU among 20-22, with at
most three workers, a 200 s wall limit and 6 GB address-space limit. Correctness
checks completed before this screen. Temporary files and outputs use the owned
checkout filesystem. All 18 pairs completed with matching verdicts, no cutoffs
and no output or allocation errors. CPU totals were 1,346.49 s for base and
1,339.09 s for head. This shared-host screen does not establish a speedup.

| ID | Base CPU s | Head CPU s | Base MiB | Head MiB |
| --- | ---: | ---: | ---: | ---: |
| 1 | 97.34 | 97.87 | 778.8 | 753.8 |
| 2 | 90.04 | 89.66 | 773.2 | 770.5 |
| 3 | 90.67 | 90.86 | 771.4 | 773.0 |
| 4 | 109.08 | 99.82 | 803.1 | 810.8 |
| 5 | 107.92 | 115.21 | 272.4 | 292.5 |
| 6 | 112.38 | 104.39 | 307.4 | 312.8 |
| 7 | 104.96 | 106.70 | 233.4 | 235.6 |
| 8 | 108.26 | 105.37 | 871.4 | 871.6 |
| 9 | 1.52 | 1.52 | 137.7 | 137.8 |
| 10 | 1.07 | 1.06 | 129.3 | 128.6 |
| 11 | 116.04 | 118.73 | 255.8 | 262.4 |
| 12 | 12.82 | 12.36 | 226.0 | 226.8 |
| 13 | 109.64 | 110.19 | 681.5 | 689.0 |
| 14 | 10.38 | 10.36 | 163.5 | 167.6 |
| 15 | 86.01 | 85.88 | 308.1 | 314.7 |
| 16 | 8.02 | 7.81 | 141.1 | 144.9 |
| 17 | 84.32 | 84.19 | 738.4 | 734.4 |
| 18 | 96.02 | 97.11 | 516.5 | 516.0 |

Fixture IDs:

1. `combinations/Problem05_label40+token_ring.02.cil-1`
2. `combinations/Problem05_label41+token_ring.01.cil-1`
3. `combinations/Problem05_label44+token_ring.02.cil-1`
4. `combinations/Problem05_label47+token_ring.01.cil-1`
5. `combinations/gcd_1+newton_2_5`
6. `combinations/gcd_1+newton_3_5`
7. `combinations/gcd_2+newton_3_7`
8. `floats-nonlinear/coral-benchmark20`
9. `hardness/hardness_kloop_100_1loop_file-46`
10. `hardness/hardness_kloop_50_1loop_file-76`
11. `hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl`
12. `neural-networks/log_5_unsafe.c-amalgamation`
13. `neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation`
14. `neural-networks/softmax_7_unsafe.c-amalgamation`
15. `seq-pthread/cs_fib_longer-1`
16. `hardness/hardness_kloop_100_1loop_file-172`
17. `nla-digbench-scaling/fermat1-ll_valuebound20`
18. `uthash-2.0.2/uthash_SFH_test9-2`

Case 5 has the largest first-pass increase: 6.8% CPU and 7.4% RSS.
A reversed-order repeat on CPU 20 completed SUCCESSFUL on both sides: base
109.05 CPU s and head 108.31 CPU s. The first CPU increase did not repeat.
Base RSS was 272.0 MiB and head RSS 290.6 MiB, a repeated increase of 6.9%
(18.6 MiB). This is below the repository's regression margin, but is not a
claim that memory use is unchanged. The screen did not record each worker's
CPU, so the repeat is a same-core pair, not a confirmed same-core comparison
with the first pair. No cross-pair averaging is used.

All 18 base/head prepared IR bodies are byte-identical after excluding the
progress preamble and temporary ModuleID line. This supports unchanged IR
for these inputs; it does not establish identical solver allocation or timing.
The original binaries and model hashes still match the frozen snapshot.

For IDs 1-17 the screen uses the manifest's ILP32/LP64 model, incremental BMC
and the unreach-call property file. ID 18 uses unlimited incremental steps.
The front end uses clang from LLVM 23.1.6. The focused configurations are
reproducible through tests/run.py or the normal ctest vereda label.

Follow-up issues: #894 tracks measurement sensitivity in related library-model
experiments. This change does not claim to resolve that issue.
