# Annotate non-capturing internal memory helpers

Issue #528. Baseline ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4,
LLVM 23.1.6, camada 0.27 and RelWithDebInfo.

The audit compares internal declarations with their intercepted walker
implementations before LLVM's function-attrs pass infers caller capture.
Non-capture says neither pointer provenance nor an absolute address is
retained; it says nothing about memory purity.

| Helper | Existing treatment and audit result |
| --- | --- |
| object_size | Already non-capturing; reads size and offset metadata. |
| library_held | Already non-capturing; marks allocation metadata. |
| assertion failures | Already non-capturing; record checks and end paths. |
| check_deref/access/alignment | Already annotated at insertion. |
| uninitialised | Already non-capturing; protects local-memory semantics. |
| check_divisor/count_zero/float_cast_overflow | No pointer arguments. |
| keep_null/address | Temporary IR protection, removed before inference. |
| atexit_run | Defined model; ordinary inference covers stored callbacks. |
| havoc | Missing annotation; writes bytes without retaining the pointer. |
| check_free | Missing annotation; validates identity, offset and lifetime. |

The two missing helpers now receive captures(none) on pointer parameters,
only for bodyless one-argument declarations. Havoc still calls writes and
Memory::havoc, giving its target nondeterministic bytes and integer
provenance. check_free still produces invalid-free checks without freeing
the object. Neither declaration receives memory, readonly, willreturn or
other purity attributes. A definition with the same name remains an
ordinary function.

The IR regression checks inference through wrappers and leaves ordinary
capturing declarations and global pointer stores unchanged. A C test calls
havoc on a local array, writes a known byte, then writes through a pointer
returned by unrelated external code. The external code cannot obtain the
private array's address from the internal helper. Main reports a false
assertion failure; the annotation proves the assertion on both ILP32 and
LP64. Pointer checks are disabled in this test to isolate alias precision
from the unrelated external pointer's validity. Controls retain ordinary
nonnull-call capture, a user-defined helper that stores its argument
globally, and actual havoc writes. The user-defined helper must preserve
the byte and set the global pointer, rather than merely finding any error.

## Validation

Nine focused configurations pass. On main, the private-array test fails
on both widths and the IR annotation expectations fail. The ordinary
capturing-call and havoc-write controls fail their assertions as expected;
the user-defined helper succeeds. The complete own suite
passes 1525 configurations with one existing skip. The imported sample
passes 934 configurations. Builds and suites use at most ten workers on
CPUs 35-39 and 75-79, separate from timing runs.

## Measurements

The eighteen-case guardrail contains seventeen archived ReachSafety tasks
from SV-Benchmarks f3feef51 with their YAML data models and the unreach-call
property, plus uthash_SFH_test9-2.i with unlimited k steps and default host
width. All runs use a 200-second wall limit and the archive uses a 6 GB
address-space limit. Sequential base/head pairs alternate order, one worker
per physical CPU 35-39, with no concurrent own builds or regression suites.

Every verdict matches main. Combined CPU is 1758.81 seconds on main and
1756.36 seconds with the annotations, a 0.14% decrease. The largest archive
CPU increase is 3.1%; peak RSS increases at most 9.1%. The initial Fermat
gain of 155.85 to 147.92 CPU seconds does not repeat in the opposite-order
confirmation, which gives 140.58 to 146.73 seconds. These measurements
show no stable broad speedup or timing regression.

Observed CPU and process RSS values follow. The peaks are measurements,
not an attribution of memory changes to these two annotations.

| Task | CPU main/head, s | RSS main/head, MiB |
| --- | ---: | ---: |
| P05-label40/ring02 | 113.47 / 111.65 | 756.1 / 782.1 |
| P05-label41/ring01 | 100.11 / 103.18 | 793.2 / 776.7 |
| P05-label44/ring02 | 107.83 / 105.24 | 764.5 / 761.0 |
| P05-label47/ring01 | 115.05 / 117.72 | 792.7 / 792.2 |
| gcd1/newton2_5 | 118.63 / 117.71 | 274.2 / 292.0 |
| gcd1/newton3_5 | 116.22 / 116.43 | 309.1 / 314.6 |
| gcd2/newton3_7 | 113.22 / 113.26 | 237.1 / 237.4 |
| coral-benchmark20 | 115.9 / 115.96 | 871.7 / 874.1 |
| kloop100/file46 | 1.64 / 1.66 | 139.0 / 139.4 |
| kloop50/file76 | 1.17 / 1.14 | 130.6 / 130.6 |
| lazyMod.brp2.4.prop1 | 127.14 / 127.16 | 263.2 / 268.4 |
| log_5_unsafe | 123.09 / 122.1 | 496.0 / 502.1 |
| poly_8_8_8_thresh_3 | 117.37 / 117.6 | 684.1 / 686.7 |
| softmax_7_unsafe | 123.92 / 125.38 | 365.8 / 398.9 |
| cs_fib_longer-1 | 91.32 / 92.21 | 315.9 / 313.2 |
| kloop100/file172 | 8.79 / 8.54 | 138.2 / 134.2 |
| fermat1/valuebound20 | 155.85 / 147.92 | 772.2 / 776.9 |
| uthash, unlimited k | 108.09 / 111.50 | 499.1 / 525.2 |

Default-check fixtures exercise the annotations separately from the
property-filtered archive. Each uses its own RUN flags. Wall times include
frontend compilation and verifier execution, in seconds.

| Fixture | Main | Annotation | Verdict on both |
| --- | ---: | ---: | --- |
| lib_realloc | 0.26 | 0.21 | SUCCESSFUL |
| lib_realloc_symbolic | 0.21 | 0.21 | SUCCESSFUL |
| lib_path_alloc | 0.21 | 0.21 | SUCCESSFUL |
| lib_fgets | 0.91 | 0.91 | SUCCESSFUL |
| stdio_readv_false | 0.21 | 0.21 | FAILED |
| 26_exStbKey | 3.71 | 3.61 | FAILED |
| 27_exStbFb | 138.64 | 135.53 | FAILED |
| 33_s3_srvr_blast_04 | 151.95 | 154.86 | FAILED |
| 11_cars | 24.73 | 24.93 | SUCCESSFUL |
| uthash, unlimited k | 108.41 | 111.82 | SUCCESSFUL |

The first lib_glob_append pair increases from 7.91 to 8.72 wall seconds.
Five alternating, initially opposite-order pairs do not reproduce that
increase: median wall time is 8.319 to 8.118 seconds and median CPU is
8.23 to 8.09 seconds. The corresponding main and annotated SMT dumps are
byte-identical after removing comments, at 274591 bytes. No speed gain
is inferred from this variation.

The measurable improvement is precision in the private-array regression:
a helper that never retains the array no longer allows unrelated external
code to obtain its pointer. The existing memory-heavy fixtures are stable;
there is no claim that these annotations accelerate them in aggregate.
