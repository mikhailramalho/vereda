# Preserve sanitizer continuations under multi-property checking

Issue #865 is caused by preparing LLVM IR under different control-flow
semantics from the walker, rather than by `_BitInt` trap-code decoding.
Clang 23.1.6 emits `llvm.sadd.with.overflow.i32` and `.i7`, each guarding
`llvm.ubsantrap(0)`. The isolated i7 check already has the correct property.
After a guaranteed first failure, InstCombine removes all non-terminator
instructions in the now unreachable continuation, including its later trap;
the walker reports its surviving `unreachable` as `__builtin_unreachable`.
The same problem affects ordinary integers, subsequent assertions and
ordinary infeasible branches inside that continuation.

The walker explicitly continues along the non-trap successor with the
original guard and no successful-edge fact under `--multi-property`, using
the arithmetic instruction's wrapped value. Single-property mode stops at
the first failure. The loader now receives that mode and temporarily wraps
sanitizer branch conditions in an opaque identity call around InstCombine.
It then substitutes the original values and deletes only its own uniquely
created function. This retains computations and checks for that existing
walking behavior without disabling optimization or inventing checks in
infeasible ordinary branches. The protected handler forms match those the
walker recognizes: trap intrinsics, division aborts and float-cast aborts.

A signed shl needs more. `nameSanitizerChecks` splits its trap into a
branch between two traps, an overflow and an undefined shift, so the branch
guarding the shl's continuation leads to that split block rather than to a
trap. The loader counts such a block as a trap and wraps the branch into it.
The walker gave both successors of a branch between two failing checks the
full guard, so under `--multi-property` a symbolic `1 << s` with `s` in
[0, 31] already reported a shift out of range on main, and, with the split
branch kept from InstCombine, so would a constant one. It now keeps the
edges of such a branch and goes on past a check only when one successor
fails it. Three regressions cover `1 << 31` and `1 << 40` followed by an
overflow, and the symbolic shift; each gives UBSan's verdicts. The three
copies of the trap names, two in the loader and one in the walker, are now
`ir::isSanitizerTrap`.

The helper uses `Function::Create` and retains its pointer, so input defining
`__vereda_keep_sanitizer_condition` is unaffected in both modes. Duplicate
predecessor branches are wrapped once. Nothing crosses a new stage boundary.

The imported `github_8700_fail` is promoted to CORE and retained by the
importer. Its two failed overflow expectations are unchanged. Its passing
signed-char increment expectation is removed: integer promotion means that
addition does not overflow and Clang emits no sanitizer check for it.

## Evidence and validation

The exact base is origin/main 51ac772235f7726943a95b81a5788d7b55195367,
fetched before creating the isolated checkout. Release, GCC 15.2, LLVM
23.1.6 and camada 0.27 are used on this machine. All build/test/timing work
is pinned to CPUs 10-19, with at most ten test/build workers and three
guardrail workers.

Five focused source regressions cover isolated `_BitInt`, a constant
int/add/sub/mul chain, single-property stopping, symbolic first overflow
with a genuinely infeasible branch, and assertions of wrapped values.
The sixth covers the user symbol collision in two modes. On the base,
the chained and wrapped-value cases report bogus assertion/unreachable
properties, and the symbolic case reports failures in the infeasible branch.
On the corrected build, each reports only the intended arithmetic failures.
The isolated and single-property cases retain their existing behavior.
The original import changes from arithmetic-overflow/assertion to two
arithmetic-overflow failures at lines 8 and 10.

The final focused run passes 11/11 configurations, including sanitizer flag
checks, the deep-IR unit test and both github_8700 imports. The complete
8,200-configuration final-source run takes 566.87 seconds with 3,359 skips.
Its sole failure is `github_10786`, a FUTURE test whose two expected
zero-divisor properties now both pass their expectations. It is promoted
without changing expectations and passes the failed-test rerun (1/1).
Together these results leave 4,841 passes, 3,359 skips and no outstanding
failures. Rust tests pass when run outside the snap confinement restriction;
the initial sandbox-only suite could not invoke the installed snap rustc.

## Upstream and remaining scope

This is intentional LLVM dead-code elimination under LLVM execution
semantics, not a trap-code bug needing an upstream compiler fix. Local LLVM
source revision 72dff2bc7e9b246540980dc8680b762f63bb69d0 still explicitly
removes non-terminator instructions from unreachable blocks. A GitHub search
of relevant LLVM InstCombine sanitizer issues and current file changes did
not identify a fix relevant to Vereda's continuation semantics.

IR already optimized by an external producer may have lost these checks
before Vereda loads it. This change cannot reconstruct them.
Follow-up issues: #886.

## Performance guardrails

The source fixtures are verified byte for byte against SV-Benchmarks commit
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25`, including the eighteenth
uthash task. The first seventeen use their YAML data models and unreach-call
property with incremental BMC; uthash uses `--unlimited-k-steps`, as in the
historical manifest. All eighteen prepared IRs are byte-identical across
base and head after removing the banner, diagnostics and temporary ModuleID.
The changed loader path is inactive without `--multi-property`.

The clean timing window follows correctness testing and uses three workers
on CPUs 10-12, each pair serially on the same CPU, alternating which build
runs first. The cap is 200 seconds wall time and 6 GB address space. There
are no concurrent builds or correctness tests from this checkout; other
agents on disjoint cores remain shared-host background. An earlier overlapping
attempt was stopped and discarded. These are diagnostic local-host measurements,
not the project benchmark-machine performance protocol.

All eighteen pairs complete within the cap; eight are SUCCESSFUL and ten
FAILED on both builds. CPU totals are 1890.12 seconds base and 1877.95 seconds
head (-0.64%); wall totals are 1896.90 and 1884.48 seconds. Peak RSS maxima
are 843232 and 910084 KiB, both from coral-benchmark20. No timeout/censored
CPU or RSS values are included in these totals. The table gives CPU seconds
and peak RSS in MiB.

Task numbers in both tables refer to these fixture names:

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

| Task | Base CPU | Head CPU | Base RSS | Head RSS | Verdict |
| --- | ---: | ---: | ---: | ---: | --- |
| 1 | 154.94 | 127.16 | 766.3 | 780.0 | FAILED |
| 2 | 110.20 | 143.58 | 772.9 | 764.1 | FAILED |
| 3 | 144.87 | 115.44 | 764.6 | 772.8 | FAILED |
| 4 | 120.30 | 152.18 | 814.6 | 772.2 | FAILED |
| 5 | 155.10 | 122.09 | 316.1 | 310.9 | SUCCESSFUL |
| 6 | 118.82 | 144.04 | 301.8 | 320.7 | SUCCESSFUL |
| 7 | 122.55 | 124.61 | 232.5 | 229.8 | FAILED |
| 8 | 136.23 | 131.44 | 823.5 | 888.8 | FAILED |
| 9 | 1.64 | 1.62 | 138.3 | 138.9 | SUCCESSFUL |
| 10 | 1.12 | 1.09 | 129.3 | 129.2 | SUCCESSFUL |
| 11 | 145.92 | 151.79 | 255.2 | 254.9 | FAILED |
| 12 | 119.90 | 134.18 | 527.6 | 532.9 | FAILED |
| 13 | 122.70 | 117.81 | 685.5 | 684.1 | FAILED |
| 14 | 122.58 | 118.69 | 400.4 | 398.5 | FAILED |
| 15 | 90.53 | 88.52 | 309.5 | 312.1 | SUCCESSFUL |
| 16 | 9.17 | 8.80 | 136.9 | 133.4 | SUCCESSFUL |
| 17 | 92.87 | 89.26 | 747.9 | 738.4 | SUCCESSFUL |
| 18 | 120.68 | 105.65 | 519.4 | 506.0 | SUCCESSFUL |

The largest completed CPU increases (tasks 2, 4, 6 and 12) are repeated
with the build order reversed, in a separate frozen timing window. All
repeat verdicts agree again. Each apparent increase reverses direction:

| Task | First base/head CPU | Reversed base/head CPU |
| --- | ---: | ---: |
| 2 | 110.20 / 143.58 | 178.59 / 167.58 |
| 4 | 120.30 / 152.18 | 191.57 / 175.89 |
| 6 | 118.82 / 144.04 | 182.77 / 176.27 |
| 12 | 119.90 / 134.18 | 194.57 / 192.49 |

The order-sensitive results and identical prepared IR support no stable
performance regression attributable to this change. They establish neither
a speedup nor tight performance equivalence. The original timing totals are
reported without averaging in this selected repeat subset.

After timing, the symbolic regression is strengthened to forbid a third
arithmetic-overflow property from its infeasible branch, and its targeted
configuration passes again without changing the binary.
