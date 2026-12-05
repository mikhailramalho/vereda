# Global constant GEPs in provenance capture tracking

Issue #917 follows #363 and the loop coverage work merged in #918.
The base is 25febe36d7aedef77d4ed599212eefa073e4e3b8, which contains
#918's merge 0a45a5c080e1ea0142c5f4d163075f2615d326d3.

LLVM 23.1.6 conservatively treats constant expressions as captures. Our
address-exposure tracker already follows pointer-preserving constant GEPs
and casts, but the provenance query used LLVM's default result. A global
array read through a constant GEP therefore failed holdsNoPointers. The
termination walker could not cover a bounded loop writing that array.

The provenance tracker now follows scalar pointer constant GEPs, bitcasts
and address-space casts to their users. Loads and pointer-operand stores
are not captures. Pointer-value stores, returns, capturing calls and
pointer-to-integer conversions remain captures. LLVM's UseCC counts return
instructions as direct captures; continuing traversal also follows its
ResultCC for pointer results. This retains the old WithRet interpretation.

A work queue avoids recursion through constant expressions. One seen-use
set and the existing 16384-use limit cover the entire query, including
expression chains and shared users. Exceeding either that budget or LLVM's
per-traversal budget conservatively reports capture. Vector-valued GEPs
and other constant expression opcodes retain the conservative fallback.

The new positive regression writes a global array in an SCEV-bounded loop,
calling a finite search loop that requires walking, then reads a[3]. It
covers 64-bit and 32-bit targets and a constant-GEP store variant. Four
negative configurations keep pointer stores, returns, calls and integer
conversions observable. The initial nonvolatile escape control was removed
by IR preparation; volatile sinks and retained functions correct that test.

## Validation

All three positive configurations fail on the exact base with a loop
unwinding assertion and UNKNOWN. All four corrected escape configurations
retain UNKNOWN on base and head. Prepared IR contains the volatile pointer
store, pointer return, retained capturing call and ptrtoint respectively.
The seven focused configurations pass on head.

The full Vereda label ran 1971 configurations: 1970 passed, one known-bug
skip (path_facts_late_branch), no failures, 138.91 seconds wall. An imported
sample selected esbmc-termination plus esbmc pointer/global names: 261
configurations, 112 passed and 149 skipped, no failures, 7.75 seconds wall.
All builds and checks used CPUs 10-19 with at most ten workers. These
counts are from final source after narrowing storage eligibility. An
intermediate rerun stopped on shared temporary-filesystem pressure and
was replaced by a complete run using checkout-local temporary files.

This issue is a synthetic capture-analysis regression, with no failing
SV-COMP fixture or action revision named in the report. Its proof does not
depend on a benchmark snapshot or an upstream fixture change.

## Historical guardrails

The paired run uses Release, GCC 15.2.0, LLVM 23.1.6 and camada 0.27. The
base binary was built from the exact commit above before the source edit.
The eighteen historical inputs retain their frozen sv-benchmarks revision
f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25. Cases 1-17 use the YAML data
model, incremental BMC and the unreach-call property; case 18 preserves the
historical host-model unlimited-k-steps invocation. Each process has a
200-second wall limit and a 6 GB address-space limit. Three workers use
CPUs 10, 11 and 12, alternating base/head order between cases. All own
builds and correctness suites finished before timing. Other agents may
use disjoint cores on the shared host; timings are diagnostic.

Base/head pairs follow; F means FAILED, S means SUCCESSFUL. Every pair
has the same verdict and completes below the limit. RSS is peak MiB.

| ID | Wall B/H s | CPU B/H s | RSS B/H MiB | Verdict |
| --- | --- | --- | --- | --- |
| 01 | 121.02/114.01 | 120.62/113.64 | 751.3/753.5 | F |
| 02 | 103.10/115.02 | 102.81/114.60 | 775.2/787.8 | F |
| 03 | 135.74/122.93 | 135.25/122.49 | 772.5/762.4 | F |
| 04 | 119.82/122.93 | 119.42/122.58 | 799.1/780.4 | F |
| 05 | 126.13/122.33 | 125.69/121.96 | 312.7/289.4 | S |
| 06 | 148.17/129.64 | 147.59/129.23 | 306.2/306.2 | S |
| 07 | 114.01/110.11 | 113.72/109.78 | 236.5/231.8 | F |
| 08 | 113.21/111.61 | 112.83/111.24 | 872.7/872.2 | F |
| 09 | 1.61/1.61 | 1.57/1.57 | 138.3/138.2 | S |
| 10 | 1.91/1.51 | 1.82/1.40 | 129.2/129.2 | S |
| 11 | 155.98/131.24 | 155.44/130.84 | 257.5/253.7 | F |
| 12 | 12.92/13.32 | 12.87/13.24 | 228.5/226.1 | F |
| 13 | 121.03/124.33 | 120.58/123.95 | 689.9/685.7 | F |
| 14 | 10.62/10.62 | 10.48/10.49 | 170.5/172.1 | F |
| 15 | 97.81/89.70 | 97.48/89.38 | 295.7/312.1 | S |
| 16 | 8.52/8.62 | 8.40/8.55 | 142.8/133.0 | S |
| 17 | 91.10/90.60 | 90.80/90.36 | 735.3/734.9 | S |
| 18 | 104.31/116.53 | 103.99/116.06 | 489.6/494.8 | S |

Task mapping:

- 01: combinations/Problem05_label40+token_ring.02.cil-1
- 02: combinations/Problem05_label41+token_ring.01.cil-1
- 03: combinations/Problem05_label44+token_ring.02.cil-1
- 04: combinations/Problem05_label47+token_ring.01.cil-1
- 05: combinations/gcd_1+newton_2_5
- 06: combinations/gcd_1+newton_3_5
- 07: combinations/gcd_2+newton_3_7
- 08: floats-nonlinear/coral-benchmark20
- 09: hardness/hardness_kloop_100_1loop_file-46
- 10: hardness/hardness_kloop_50_1loop_file-76
- 11: hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl
- 12: neural-networks/log_5_unsafe.c-amalgamation
- 13: neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation
- 14: neural-networks/softmax_7_unsafe.c-amalgamation
- 15: seq-pthread/cs_fib_longer-1
- 16: hardness/hardness_kloop_100_1loop_file-172
- 17: nla-digbench-scaling/fermat1-ll_valuebound20
- 18: uthash-2.0.2/uthash_SFH_test9-2

The final first-pass CPU increases above ten percent were case 02
(11.5 percent) and case 18 (11.6 percent). Their recorded CPU is 11 for
both sides, and actual bound/check/symbol sequences match. Reverse-order
same-core repetitions completed sequentially on CPU 11:

| ID | Wall B/H s | CPU B/H s | RSS B/H MiB | Verdict |
| --- | --- | --- | --- | --- |
| 02 | 99.50/95.89 | 99.16/95.53 | 772.2/779.9 | F |
| 18 | 100.30/95.60 | 99.99/95.30 | 489.9/535.9 | S |

Both timing flags reversed direction (CPU ratios 0.963 and 0.953). Their
prepared IR, every SMT dump through the observed final bound (9 and 1001),
bound sequences and check/symbol counts are identical between base/head.
There is no repeated slowdown in these measurements. These local runs do
not establish a stable speedup or regression. The uthash repeat's peak
RSS rose by 46 MiB (9.4 percent); its first pair rose by 5.2 MiB. No run
hit the wall or address-space limit. Source and binary hashes remained
unchanged throughout final measurements, with no own verifier descendants
remaining afterward.

## Rejected storage promotion

The first implementation also used the precise query for ownsArrays.
All eighteen verdicts matched, but cs_fib_longer-1 changed its bound-9
formula from a shared 64-bit-index byte array to private 32-bit-index
arrays (2537 versus 1536 SMT lines). The first CPU pair was 97.39 versus
165.23 seconds. That single shared-host pair does not establish a stable
regression, but the changed query demonstrates unintended heuristic scope.
The other five timing flags had identical prepared IR, all bounded SMT
dumps, bound sequences and check/symbol counts. Their CPU variation cannot
be attributed to a changed dumped formula.

The final change retains ownsArrays' exact existing conservative LLVM
WithRet predicate. Its ownership cache still avoids repeated queries.
The final Fibonacci prepared IR, every observed-bound SMT dump and all
bound/check/symbol sequences match the base after this narrowing.
The corrected capture analysis remains available for semantic decisions,
including holdsNoPointers. A general array profitability change belongs
in its own measured experiment, tracked in #925. No task-specific rule or
threshold was added.

A first diagnostic attempt stopped on shared /tmp space pressure; its own
46 MB output was removed. Bounded diagnostics used the checkout filesystem
with a per-file limit and no bound beyond the completed solver run.

Follow-up issues: #173 (timeout accounting), #925 (array profitability).
