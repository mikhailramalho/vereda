# End paths after definite nonnull failures

Issue #699, PR #842. Original head: 58071df9bc787f492e9312461d55d6a7d0f8c76e.
Baseline: ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4. The source fix and tests
are in 142fd7e3. Measurements use LLVM 23.1.6, camada 0.27, mimalloc 3.7.0
and RelWithDebInfo, with identical dependencies for both binaries.

The CI benchmark found a framebuffer regression missed by the original local
screen: unchanged esbmc-unix2/27_exStbFb, with its own default RUN options,
rose from 61.41 to 226.92 seconds and 1055 to 2371 MB. Walk time stayed near
one second; solving accounted for the increase. Local reproduction took
129.82 seconds on main; the original PR head exceeded a 400-second cap while
solving bound 8. The killed frontend's reported peak RSS is incomplete and
is not used as a head memory measurement.

A recovering nonnull handler is reached only after its contract has failed.
The walker records that failure, then ends the path in single-property mode,
using the same policy as assert(false). Multi-property mode still explores
the continuation. The existing accessChecked gate remains first, so disabled
or filtered checks never prune a path. A raw nonnull helper ends its path only
when its pointer-null predicate folds to true. A symbolic raw predicate keeps
both alternatives and supplies no assumption. The failing contract stays
recorded at its original source location, and NULL still reaches that failure.
No solver threshold or scheduling policy changes.

Before this change, a failed recovering handler continued and participated in
later joins and checks. On the final bound-8 dump, the fix restores main's
exact declarations, term definitions and base constraints. The two dumps are
both 2,177,640 bytes and differ only in the final violation OR's association.
Parsing that assertion gives identical 133 let bindings and identical flattened
OR leaf multisets: 2140 leaves, 2139 unique. This is a statement about main
versus the fixed encoding. The original PR has extra guard definitions and
renumbered references; equal unique-leaf counts alone do not establish an
alpha-equivalence proof for that original formula. These observations do not
establish a new array or object-layout cause.

A rejected alternative normalized simple recovering diamonds to straight-line
nonnull helpers while retaining the exact pointer, source location and guard.
It required a single predecessor, an unconditional rejoin, no other handler-arm
effects, equal PHI payloads, and correct EQ/NE branch polarity. All 43 existing
nonnull configurations passed, but framebuffer still exceeded 400 seconds;
paired main finished in 128.52 seconds. This alternative is not retained.

## Validation

A new C++ unit checks 32- and 64-bit recovering handlers and raw helpers.
Definite failures end single-property paths only after their check is recorded.
For symbolic raw predicates, the NULL violation and a later reach_error are
jointly satisfiable, catching accidental symbolic precondition assumptions.
Multi-property, disabled-pointer and filtered-property continuations are also
checked. The original PR records two checks after a literal failing handler;
the fix records one. The unit requires the latter behavior.

The source prefix regression reaches a null contract on the third loop
iteration. Its direct run observes bounds 1, 2, 4; the test requires bound 4
and excludes bound 3. Its multi-property configuration also requires
the later assertion to fail, guarding continuation and prefix reuse (#175,
#277). All 47 focused nonnull configurations pass. The full own suite ran
1565 selections with no failures and one existing skip; the imported sample
ran 934 selections, 444 passing and 490 skipped, with no failures. Formatting
and strengthened expectations were rebuilt and the focused set rerun after
those suite runs; no algorithm changed afterward.

## Measurements

Builds and suites used at most ten workers on the assigned CPUs. The first
paired affected measurement used CPU 30, serial head then main, with no own
build or suite running concurrently. Main took 112.50 seconds and 1005796 KiB
peak RSS; the fix took 108.00 seconds and 1006704 KiB. This supports removal
of the observed regression, not a general speedup. Both runs report
rect.null-pointer-dereference.5 at source line 146, bound 8. The fixture's
existing mmap/model ambiguity remains #625; this comparison is not a claim
of a demonstrated application fault.

The final opposite-order framebuffer pair, main first on CPU 30, took
131.63 / 115.21 seconds and 1007768 / 987640 KiB (main / fix). It reports the
same property, location and bound. The two paired orders establish removal
of the observed regression; their different apparent gains do not establish
a general framebuffer speedup.

The final 18 guardrails and framebuffer pair used at most ten paired workers
on physical CPUs 25-34, after other work finished. Each pair runs serially on
one CPU with alternating order; CPU 30 stayed reserved for framebuffer until
its pair ended. No own build or suite overlapped. Guardrails use a 200-second
wall cap and 6 GB address-space cap per arm. Framebuffer uses the same memory
cap and a 400-second wall cap. Shared-host and order noise remain possible.

The first 17 tasks use archived SV-Benchmarks revision
f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25, their YAML data models, and the
unreach-call property. The eighteenth uses the requested uthash fixture with
--unlimited-k-steps, default checks and host width. All 18 verdicts match and
all runs finish within their cap. CPU time increases are at most 3.33%; peak
RSS increases are at most 4.45%. The apparent 7.6% Fermat improvement is
unconfirmed and no speedup is claimed. The optional repeat was stopped at the
user's stop request; its incomplete figures are excluded.

| Task | CPU main/fix, s | RSS main/fix, MiB |
| --- | ---: | ---: |
| P05-label40/ring02 | 111.34 / 111.3 | 781.1 / 755.1 |
| P05-label41/ring01 | 101.53 / 103.04 | 781.1 / 768.3 |
| P05-label44/ring02 | 102.81 / 101.82 | 760.6 / 761.5 |
| P05-label47/ring01 | 111.15 / 112.19 | 780.8 / 793.7 |
| gcd1/newton2_5 | 115.23 / 115.9 | 273.7 / 275.6 |
| gcd1/newton3_5 | 112.9 / 112.41 | 300.2 / 313.6 |
| gcd2/newton3_7 | 110.97 / 112.02 | 236.0 / 235.6 |
| coral-benchmark20 | 113.86 / 113.65 | 889.9 / 872.8 |
| kloop100/file46 | 1.56 / 1.5 | 139.6 / 139.6 |
| kloop50/file76 | 1.07 / 1.04 | 129.9 / 129.9 |
| lazyMod.brp2.4.prop1 | 126.5 / 125.96 | 268.4 / 268.5 |
| log_5_unsafe | 112.23 / 114.44 | 533.8 / 531.9 |
| poly_8_8_8_thresh_3 | 111.56 / 110.02 | 690.2 / 686.8 |
| softmax_7_unsafe | 109.24 / 112.88 | 399.6 / 398.8 |
| cs_fib_longer-1 | 86.12 / 85.64 | 311.6 / 310.9 |
| kloop100/file172 | 8.43 / 8.5 | 143.3 / 134.9 |
| fermat1/valuebound20 | 138.19 / 127.73 | 768.9 / 795.5 |
| uthash_SFH_test9-2 | 101.07 / 101.15 | 493.5 / 499.0 |

Follow-up issues: #625 (existing framebuffer model and witness ambiguity).
