# Opaque LLVM return addresses

Issue: #913. Base: `25febe36d7aedef77d4ed599212eefa073e4e3b8`.

The walker rejected `llvm.returnaddress`, stopping five LDV tasks after
#903 removed their earlier asm refusals. PR #903 is merged at `ae766b3d`,
and that merge is an ancestor of this base; this change is not stacked on
an unpublished asm patch.

The [LLVM LangRef][langref] requires an immediate depth, permits zero when
an address cannot be identified, and describes nonzero depths as unreliable.
The walker now gives depth zero one symbolic pointer-width integer per
function activation, stored in its Frame. Each query converts that integer
through the existing `Memory::fromAddress` path. Moving or checkpointing a
frame preserves its value; a new activation starts with an independent
symbol. Higher depths receive a fresh integer per query, without assuming
stability of an unreliable target-specific result. Nonconstant depths remain
unsupported if they reach the walker; LLVM itself requires an immediate.

This uses the existing outside-pointer abstraction (#137): exposed objects
and the outside alternative, rather than arbitrary internal object IDs.
Null and exposed-data aliases remain possible. No nonnull, code/data
separation, fixed layout or equality between activations is asserted. A
single fixed token for every call was rejected because it could wrongly
prove equality across different activations. Distinct tokens were rejected
because machine continuations can coincide. A new code-layout reservation
API was unnecessary for conservative support.

The precision limitation is observable: the native x86-64 assertion that a
return address differs from a global's address passes, while this model can
report FAILED by selecting the exposed global. That refinement is tracked
in #921; it is not claimed fixed here.

## Correctness

Six C fixtures provide eight configurations, including a 32-bit pointer/int
round trip. They cover repeated depth-zero queries across nested calls and
incremental checkpoint/resume, a stored value and integer round trip,
separate activations that may differ, a higher-depth value, an invalid write
and an invalid free. All six fixtures stop at unsupported returnaddress on
the exact base. All eight configurations pass in the final suite, including
the 32-bit pointer/int round trip.

The prepared stability fixture still contains five intrinsic calls, so its
checks exercise the walker rather than relying on all queries being folded
away. Two native positive programs pass with LLVM 23.1.6 at -O0; the native
cross-activation equality assertion aborts, as expected. The higher-depth
fixture was not executed natively. No claim is made that different call
sites must universally yield distinct machine addresses.

`taskset -c 30-39 ctest --test-dir build -L vereda -j8 --output-on-failure`
selected 1,972 tests: 1,971 passed, one existing test was skipped
(`vereda/path_facts_late_branch`), and none failed, in 124.32 seconds. The
imported builtin, function-pointer and pointer-cast sample selected 147
tests: 126 passed, 21 were skipped, and none failed, in 5.24 seconds.

Both binaries were built locally with LLVM 23.1.6, camada 0.27 and the
existing mimalloc configuration. The base walker was rebuilt from the exact
base revision, its executable and identical models saved, then the patched
walker restored and the complete head rebuilt before final validation.
Source and binaries stayed frozen through suites and timed runs. No earlier
issue's measurements are reused.

## Original inputs and timing setup

The actual workflow pin is SV-Benchmarks
`55691fcec091b80732d047a59aca1a37ac2453c8`. Each of the five unchanged LDV
source files was checked against its pinned Git blob, and against upstream
HEAD `033f2a20c9384f79225e98d060a7b3719d5a66e7`: all five source blobs,
their YAML metadata and the reachability property are unchanged. The
existing metadata and unreach-call property are used with -m64, without
source rewriting or asm changes.

The five original inputs are measured first with a 60-second wall cap and
4 GiB address-space limit, base then head on the same core. The separate
historical 18-case screen uses its original frozen fixture revision
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25`, alternating base/head order,
a 200-second cap and 6 GB address-space limit. Both stages run only after
correctness checks, with at most three workers on CPUs 30-32. Other agents
use disjoint cores on this shared host, so timings remain diagnostic.

The five original inputs all stop at the intrinsic on base. On head they
run to the 60-second cap without that refusal. All five head measurements
are censored; there is no additional completed SV-COMP verdict and no
speedup claim. These early-refusal/timeout pairs are not timing regressions
against a completed proof or counterexample. The table identifies each
unchanged input by kernel version, rule family and driver.

| Input | Base UNKNOWN s | Head |
| --- | ---: | --- |
| 4.2-rc1, 43_2a, md-mod | 15.15 | timeout 60 s |
| 4.2-rc1, 32_7a, md-mod | 15.15 | timeout 60 s |
| 3.14, kernel-locking-spinlock, autofs4 | 5.43 | timeout 60 s |
| 3.14, kernel-locking-mutex, autofs4 | 5.63 | timeout 60 s |
| 3.14, alloc-spinlock, autofs4 | 10.01 | timeout 60 s |

All 18 historical pairs completed with matching verdicts and no censored
runs. None crossed the benchmark regression thresholds: head above 1.5
times base and at least 2 seconds or 200 MiB higher. The maximum completed
head/base wall ratio was 1.078; the maximum external peak-RSS ratio
was 1.053. These shared-host measurements do not establish a speedup.

| Case | Base s | Head s | Base MiB | Head MiB | Verdict |
| ---: | ---: | ---: | ---: | ---: | --- |
| 1 | 103.50 | 102.10 | 777.3 | 779.0 | FAILED |
| 2 | 95.40 | 96.50 | 785.4 | 775.0 | FAILED |
| 3 | 97.00 | 96.69 | 759.3 | 770.2 | FAILED |
| 4 | 104.20 | 104.10 | 794.2 | 811.3 | FAILED |
| 5 | 110.81 | 110.81 | 292.7 | 308.3 | SUCCESSFUL |
| 6 | 107.70 | 107.40 | 307.8 | 305.0 | SUCCESSFUL |
| 7 | 106.91 | 106.31 | 236.9 | 236.3 | FAILED |
| 8 | 108.61 | 109.01 | 872.1 | 891.9 | FAILED |
| 9 | 1.61 | 1.71 | 137.7 | 137.7 | SUCCESSFUL |
| 10 | 1.21 | 1.21 | 129.3 | 128.7 | SUCCESSFUL |
| 11 | 118.82 | 118.02 | 255.1 | 259.0 | FAILED |
| 12 | 12.72 | 12.72 | 228.4 | 227.5 | FAILED |
| 13 | 110.01 | 111.71 | 689.0 | 687.7 | FAILED |
| 14 | 10.42 | 10.32 | 171.6 | 163.4 | FAILED |
| 15 | 85.59 | 85.99 | 315.2 | 311.1 | SUCCESSFUL |
| 16 | 8.12 | 8.02 | 136.9 | 137.0 | SUCCESSFUL |
| 17 | 84.69 | 85.29 | 735.1 | 734.9 | SUCCESSFUL |
| 18 | 90.89 | 98.00 | 515.1 | 523.9 | SUCCESSFUL |

Historical case identifiers:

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

Follow-up issues: #921 (more precise return-address provenance).

[langref]: https://llvm.org/docs/LangRef.html#llvm-returnaddress-intrinsic
