# Check arguments declared nonnull

Issue #699. Baseline: ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4. LLVM 23.1.6,
camada 0.27, RelWithDebInfo; local x86-64 host.

The installed glibc headers mark specific arguments nonnull. Clang's front end
does not encode these source attributes as LLVM nonnull parameter attributes.
Recoverable nonnull-attribute instrumentation retains them, including fclose's
stream, fputs's stream, freopen's stream but not its nullable pathname,
getline/getdelim's stream, scandir's pathname, and atexit's callback.

Use the existing default-on pointer-check policy. Assertions remain
independent. Filtered properties and --ub-pointer-check=false add no checks
and make no assumptions from these contracts. Existing recoverable handlers
are removed in those modes, before optimization. LLVM nonnull attributes
supplied directly on bodyless declarations or callsites are preserved as
pointer checks before the attributes are stripped. Definitions and linked
models retain the existing attribute-stripping behavior; explicit source
attributes still receive Clang's checks.

The walker records a NullDereference property at the call's source location,
with UBSan's diagnostic wording. A definite failure ends its path in single-
property mode; symbolic raw preconditions and multi-property checks continue.
Disabled or filtered checks make no assumptions and do not prune. Diagnostic
runtime descriptors are discarded before object layout. The final policy and
CI regression investigation are recorded in
[the failure-path follow-up](2026-12-04-nonnull-failure-paths.md).

C2y's null-plus-zero memory policy remains in force. Redundant sanitizer
handlers for the existing length-checked memory operations are removed only
when every continuation reaches the guarded operation first, at the same
source site, and that operation consumes the exact SSA pointer the handler
predecessor compared with null. Debug atoms on memory intrinsics are ignored
while column, scope and inlining site remain significant. Sibling argument-
check diamonds are traversed with a worklist. Raw LLVM nonnull contracts
remain explicit checks even on memory operations.

All seven original cases were SUCCESSFUL on the baseline and FAILED with the
change at both 32 and 64 bits. Scandir uses a bounded walk with unwinding
assertions disabled, isolating its precondition from the model's
nondeterministic directory length. Native 64-bit null-input twins under LLVM
23 UBSan diagnose the same seven calls. ESBMC 8.8.0 diagnoses getline and
atexit but reports SUCCESSFUL for the other five bounded fixtures.

The policy extends existing default pointer checks rather than adding an opt-
in UB flag: a nonnull precondition is checked even when a model does not read
through that pointer. An unchecked fopen result can therefore expose a real
failure path when passed to fputs. The nullable pathname of freopen remains
accepted.

The original pre-CI own suite completed 1,561 selections with no failures and
one existing KNOWNBUG skipped. The imported sample selected 934 tests (444
passed,
490 skipped), with no failures or recorded verdict changes. The check adds no
assumptions in unreach-call or no-overflow mode; regressions reach reach_error
and signed overflow after the null call respectively. Both last-occurrence
forms of the pointer flag, disabled assertions, explicit source and raw
contracts, source location, and user definitions are covered. Freed-but-
nonnull unused atoi/strlen calls retain model-read coverage independently of
the new source preconditions.

## Original pre-CI measurements

The following screen predates CI's framebuffer regression. Its neutral
results did not cover that affected case and are not the final validation.
See [the failure-path follow-up](2026-12-04-nonnull-failure-paths.md) for the
completed investigation, final correctness gates and 19 paired measurements.

Both builds used RelWithDebInfo, LLVM 23.1.6, camada 0.27 and mimalloc 3.7.0,
with dependencies downloaded or supplied to CMake. Builds and suites used CPUs
25-29 and 65-69, at most ten workers. Paired timings used one worker per
physical CPU 25-29, sequential base/head runs on the same CPU with alternating
order, and no concurrent own build or suite.

The first 17 guardrails use SV-Benchmarks revision
f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25, their YAML data models, and unreach-
call with incremental BMC. The eighteenth is the requested
uthash_SFH_test9-2.i command with --unlimited-k-steps, default checks and host
width. Every run has a 200-second wall cap and a 6 GB address-space cap. In
that original screen, all 18 verdicts matched, and every run finished within its
cap. The source
preconditions are filtered out on the 17 unreach-call tasks.

Original paired CPU and peak process RSS measurements follow. Short task
labels identify the archived guardrails; P05 rows are the four
Problem05/token_ring combinations, and lazyMod is the hardware BV task.

| Task | CPU base/head, s | RSS base/head, MiB |
| --- | ---: | ---: |
| P05-label40/ring02 | 112.72 / 113.52 | 760.7 / 766.2 |
| P05-label41/ring01 | 99.84 / 104.14 | 757.5 / 796.8 |
| P05-label44/ring02 | 103.64 / 100.22 | 755.4 / 762.4 |
| P05-label47/ring01 | 113.34 / 113.89 | 777.7 / 788.3 |
| gcd1/newton2_5 | 115.48 / 116.58 | 293.3 / 294.2 |
| gcd1/newton3_5 | 118.01 / 120.46 | 300.6 / 311.0 |
| gcd2/newton3_7 | 122.37 / 118.71 | 236.6 / 236.3 |
| coral-benchmark20 | 117.36 / 120.77 | 871.6 / 889.5 |
| kloop100/file46 | 1.67 / 1.83 | 139.6 / 139.0 |
| kloop50/file76 | 1.18 / 1.18 | 129.9 / 130.5 |
| lazyMod.brp2.4.prop1 | 130.29 / 129.42 | 265.0 / 261.5 |
| log_5_unsafe | 123.54 / 126.6 | 502.3 / 527.3 |
| poly_8_8_8_thresh_3 | 119.38 / 120.89 | 689.1 / 692.6 |
| softmax_7_unsafe | 127.88 / 125.87 | 399.3 / 399.0 |
| cs_fib_longer-1 | 90.71 / 90.93 | 312.4 / 311.8 |
| kloop100/file172 | 8.51 / 8.51 | 138.1 / 134.2 |
| fermat1/valuebound20 | 148.69 / 147.76 | 794.1 / 797.2 |
| uthash_SFH_test9-2 | 108.39 / 106.02 | 490.3 / 493.1 |

The only first-pass increase above 5% was short kloop100/file46: 1.67 to 1.83
CPU seconds. Five paired repeats on CPU 25, starting with head and then
alternating order, gave medians 1.56/1.57 seconds, with ranges
1.54-1.60/1.55-1.60. Wall medians were 1.6113/1.6105 seconds; RSS medians were
142,940/142,956 KiB. This does not show a stable timing regression. Other
original CPU changes ranged from -3.30% to +4.31%; the largest RSS increase
was 5.18%. No broad speed improvement is claimed.

Default-check library cases were measured separately in five paired runs each.
Medians include frontend compilation and verifier execution. The fclose
reproducer deliberately changes from SUCCESSFUL to FAILED; the other four
verdicts remain unchanged.

| Default-check case | Wall base/head, ms | RSS change |
| --- | ---: | ---: |
| lib_puts_safe | 139.2 / 139.9 | +0.44% |
| stdio_getline_buffer_false | 226.4 / 219.7 | +1.34% |
| lib_popen | 138.3 / 138.7 | +1.40% |
| stdio_fopen64 | 138.2 / 138.4 | +0.51% |
| nonnull_fclose_false (LP64) | 139.3 / 140.7 | +1.34% |

These small wall-time differences do not establish a speed change. Median RSS
increases on these affected cases were 0.44-1.40%.

Original review shares each of the seven source cases between ILP32 and
LP64 RUN configurations. All fourteen configurations pass after folding
the identical source twins; implementation code is unchanged.
