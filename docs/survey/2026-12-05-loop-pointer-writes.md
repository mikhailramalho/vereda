# Scalar loop writes through invariant pointers

This slice of #916 extends the arbitrary-iteration pre-state used by loop
transitions and counted-loop termination skipping. It places destinations
reached through invariant current-frame pointer arguments, calls, or loads
before the loop. It does not claim to solve the original 37 tasks: their
original result manifest was not available, and the reconstructed workload
and the newly supported transitions are reported separately below.

## Proof boundary

The analysis collects known globals/outer allocas and other underlying SSA
roots. The walker checks that every new root is bound in this frame and
remains invariant in this loop. A callee formal is not read using an outer
frame's bindings. Recursive call graphs, unmapped formals, varying roots,
allocation/free/lifetime effects and unknown effects fall back.

A private fixed callee-local alloca is allowed only when LLVM proves that
neither its address nor provenance escapes, including through return. A
bodyless verifier builtin with a K&R declaration follows the walker's
existing name-based semantics. Unknown read-only declarations still fall
back; attributes do not supply executable semantics for their bodies.

The memory query is read-only. It traverses explicit pointer choices and
array-store DAGs without a destination-count or provenance-depth cutoff.
It rejects unexplained/integer-derived pointers, constant objects, and any
null arm not excluded by the loop guard. A null base can gain a nonzero
loop offset, so simply ignoring object zero would be unsound. Object plans
are deduplicated, including aliases between known and new roots.

All known and new objects in a newly supported loop must have integer-only
provenance. The structural proof follows captured source-array edges, not
only today's source contents or a bounded reachability graph. Scalar
integer/float stores write integer provenance, including integer values
computed by ptrtoint; this does not justify integer-derived destinations.
Pointer stores and copies, including atomic memory transfers, fall back
for the new path. Known-only objects retain their static provenance proof.

Every root, effect, object, initialization snapshot and fresh phi is
validated before any havoc. Whole-object havoc preserves object size,
existence and liveness. It is joined with the old state outside the loop
entry guard. Under uninitialized-read checking, each byte keeps old-init
OR fresh-init, so untouched uninitialized bytes can still violate a check.
Copy shadows can reset initialized bytes to uninitialized: possible copied
load/argument/call results, through phi/select/casts too, therefore fall
back under that option. The existing initialization representation's
MaxBytes limit applies; there is no destination-count limit.

The stricter effect scan initially rejected 16 legacy-success counted
loops in 13 workload tasks. Ten loops were harmless K&R nondet-call type
mismatches and were restored to the walker's existing semantics. Private
callee-local storage is also preserved when proved noncapturing. The final
structural census rejects six legacy-success loops in six tasks, all with
allocation or lifetime effects. Those effects cannot safely be restored
by ignoring changes to object existence or liveness.

## Reconstructing and auditing the workload

Base: 25febe36d7aedef77d4ed599212eefa073e4e3b8. The original #363 change
landed as PR #918, merge 0a45a5c080e1ea0142c5f4d163075f2615d326d3.
Its workflow defaults to sv-benchmarks revision
55691fcec091b80732d047a59aca1a37ac2453c8. The corresponding action has
only skipped checks and no downloadable 379-task measurement manifest;
this is source/action provenance, not a claim that the benchmark ran there.

The workflow parser's groups, categories, exclusions, property handling,
patterns, task parsing and input dependency logic match the current parser.
It selects 2,634 Termination tasks, with 1,604 expected true and 1,030 false.
All required inputs were present. Running the real termination analysis
normalization gives the original partition: 1,254 uncounted-only tasks,
966 counted-only/no-loop tasks, and 414 mixed tasks, of which 35 have unseen
control flow. The remaining 379 contain 308 true and 71 false tasks:
251 ILP32 and 128 LP64. Counting before normalization instead gives 380;
that was rejected as the wrong reconstruction.

The exact selected-manifest SHA256 is:

```
59142caec9d06f570b3abd5aeba2bbf68d56e8d10f5825698ed4d8113309da0a
```

Current upstream sv-benchmarks HEAD was
033f2a20c9384f79225e98d060a7b3719d5a66e7. All 2,634 selected task names,
labels, models and inputs match. The 379 tasks' 831 YAML/input/header/
property dependencies are byte-identical between these revisions. There
are 72 changed C-tree paths globally, but none affects this workload.
The owned fixture checkouts were read-only during verification.

Among the 379, 72 tasks have a nonconstant counted loop with an old
unplaceable-write rejection: 49 true and 23 false. A preliminary syntactic
filter selected 27 tasks. A prefix-three read-only runtime probe completed
25 and timed out on two, finding nine valid candidate visits in eight true
tasks. All nine destinations were stack objects; this is not corpus heap
coverage. Dedicated native controls exercise one and two real heap objects.

One of those eight tasks, natsteven_sorts_mer_tract_term, already succeeds
in 0.167 s on base. The other seven time out after 60 s on both binaries.
Production transition construction succeeds for all seven at prefix three.
A separate diagnostic walker confirms acceptance of their outer summaries,
with remaining checks at nested loops: array01's while(a[i] > 0),
bubblesort's inclusive j <= i loop, and diff's j < l2 && !found loop.
These are remaining nested counting/range limitations, not new answers.
The diagnostic accessor was removed from the product header; its audit
patch and statically linked diagnostic binaries were retained as evidence.

## Correctness checks

Four native positive controls cover guarded heap writes, current-frame
arguments, a pointer loaded before the loop, and two select destinations.
The 64-bit baseline controls are UNKNOWN; the new binary returns TRUE in
both data models.
Two negative controls keep UNKNOWN: a later write through the other select
arm, and an outside-loop uintptr_t value stored then loaded as a pointer.

The transition unit tests cover mixed global/argument aliases, repeated
callee frames, unchanged objects, partially initialized argument targets,
copy-shadow resets, private versus escaping callee locals, atomic transfers,
and unknown read-only declarations. Memory unit tests cover 300 destination
objects, a 300-store provenance DAG with a hidden private pointer, captured
copy-source provenance, nullable roots, unexplained arrays and read-only
failure without state mutation, with additional 32-bit controls.

The final own suite has 1,977 tests: 1,976 pass and one known-bug skip.
Eleven Rust setup failures in the initial sandbox run were rerun with the
same installed local snap compiler accessible; all eleven pass. Compiler:
rustc 1.100.0, LLVM 23.1.5. All 79 active imported loop tests pass. An initial
120-test name-only sample selected future tests that all skipped; it is
excluded from executed coverage.

## Measurements

The paired workload uses the original data model, the Termination property
file, --incremental-bmc, and no explicit unwind or k-step override. Each run
has a 60 s wall cap, 4 GiB address space and 256 MiB file limit. Pairs use
the same core, alternating first binary by task id. The controller
recorded all 758 attempts, with identical normalized classes per task:

| Outcome per binary | Base | Head |
| --- | --- | --- |
| SUCCESSFUL | 189 | 189 |
| Wall cutoff | 172 | 172 |
| Output limit | 11 | 11 |
| Explicit out-of-memory error | 7 | 7 |

All 189 answers are expected true. Of 308 expected-true tasks, the remaining
117 hit the wall cap and two ran out of memory. All 71 expected-false tasks
remain unproved: 55 wall cutoffs, 11 output limits, five memory errors.
There are no new answers, wrong answers, changed classes or new cutoffs.
The six stricter allocation/lifetime cases also retain their outcomes.

The output-limit class has exit 153 and exactly 268,435,456 log bytes;
these are censored runs, separate from the seven actual out-of-memory
errors per binary. All 36 raw error logs were inspected. The 22 completed
capped logs were losslessly compressed after the controller ended, with
original-content hashes verified by decompression and a storage manifest.
No other agent's files were changed.

For the 189 same-verdict pairs with complete accounting, CPU totals are
1,618.90 s base and 1,631.47 s head (+0.78%). This subset excludes every
cutoff and error, and does not measure whole-workload CPU. No pair crosses
the repository's wall/RSS margins (1.5 times and 2 s / 200 MiB). Smaller
material differences were retained for review.

Two selected outliers were measured again in reverse order, on their
original core 10, after all own builds and correctness suites had ended.
The stage split is explicit:

| Case | Stage | CPU base/head (s) | RSS base/head (MiB) |
| --- | --- | --- | --- |
| SFH10-3 | Full workload | 34.52 / 48.42 | 285.09 / 299.34 |
| SFH10-3 | Reverse pair | 38.73 / 39.05 | 273.42 / 298.90 |
| FNV9-1 | Full workload | 39.26 / 39.08 | 288.88 / 336.07 |
| FNV9-1 | Reverse pair | 38.96 / 39.35 | 326.48 / 334.23 |

These are uthash-2.0.2/uthash_SFH_test10-3.yml and
uthash-2.0.2/uthash_FNV_test9-1.yml. All four reverse runs succeed. The
first SFH CPU increase (+40.3%) becomes +0.83% in reverse order. The first
FNV RSS increase (+16.3%) becomes +2.37%. SFH RSS is higher in both stages,
by 14.24 and 25.48 MiB (+9.32% in reverse); its magnitude varies and remains
a reported memory cost. No speedup or stable CPU regression is claimed.

The historical 18 guardrails retain the frozen fixture revision
f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25 and their existing configurations:
1-17 use incremental unreach-call with the recorded data model; 18 uses
the default property and host target with unlimited k-steps. Source hashes
were verified before the stage. All 36 attempts finish, with ten FAILED
and eight SUCCESSFUL verdicts on each binary, and no errors or cutoffs.

| ID | CPU base/head (s) | RSS base/head (MiB) | Verdict |
| --- | --- | --- | --- |
| 1 | 105.49 / 103.99 | 770.00 / 757.93 | FAIL |
| 2 | 95.98 / 96.84 | 774.31 / 776.98 | FAIL |
| 3 | 97.92 / 97.44 | 761.79 / 759.36 | FAIL |
| 4 | 106.17 / 105.63 | 778.85 / 810.25 | FAIL |
| 5 | 110.74 / 110.75 | 292.78 / 295.14 | PASS |
| 6 | 107.82 / 107.81 | 305.58 / 313.52 | PASS |
| 7 | 103.60 / 102.96 | 236.29 / 236.43 | FAIL |
| 8 | 104.25 / 105.64 | 870.12 / 891.67 | FAIL |
| 9 | 1.52 / 1.55 | 138.33 / 138.27 | PASS |
| 10 | 0.98 / 0.95 | 129.35 / 129.30 | PASS |
| 11 | 113.94 / 111.98 | 253.98 / 260.41 | FAIL |
| 12 | 12.40 / 12.77 | 226.04 / 225.55 | FAIL |
| 13 | 101.71 / 98.52 | 685.95 / 684.22 | FAIL |
| 14 | 8.76 / 8.75 | 172.30 / 172.09 | FAIL |
| 15 | 83.59 / 83.83 | 308.83 / 309.59 | PASS |
| 16 | 6.59 / 6.64 | 142.89 / 133.05 | PASS |
| 17 | 71.90 / 72.13 | 733.68 / 735.69 | PASS |
| 18 | 91.70 / 93.34 | 513.88 / 517.12 | PASS |

The abbreviated id mapping is: 1-4, Problem05 labels 40, 41, 44 and 47
with their token_ring combinations; 5, gcd_1+newton_2_5; 6,
gcd_1+newton_3_5; 7, gcd_2+newton_3_7; 8, coral-benchmark20; 9,
hardness kloop100 file46; 10, hardness kloop50 file76; 11,
btor2c-lazyMod.brp2.4; 12, log_5_unsafe; 13, poly_8_8_8_thresh_3_unsafe;
14, softmax_7_unsafe; 15, cs_fib_longer-1; 16, hardness kloop100 file172;
17, fermat1 valuebound20; 18, uthash_SFH_test9-2.

No pair crosses the repository margins or the predeclared smaller
review thresholds (CPU above 5% and 0.25 s, or RSS above 5% and 10 MiB).
CPU totals are 1,325.06 s base and 1,321.52 s head (-0.27%), without a
speedup claim. The largest CPU increase is log_5 (+2.98%, 0.37 s), and
the largest RSS increase is label47 (+31.40 MiB, 4.03%). There were no
own builds or suites running during any timed stage.

Builds, tests and benchmarks run locally on CPUs 10-19. Timing uses at most
three fixed-core workers, after this agent's builds and suites finish.
Shared-host timings are diagnostic. The historical guardrails use 200 s
and 6,000,000,000-byte address-space caps; all file caps are 256 MiB.
Cutoffs retain wall time and verdict and are excluded from paired CPU/RSS
comparisons. Missing child accounting remains unknown. Harnesses have an
overall deadline,
owned-process-group cleanup and fixed core buckets, with forced-cutoff
self-tests. New stages require 6 GiB free space. Setup errors in diagnostic
scripts were preserved and excluded.

Follow-up issues: #948 (callee formal mapping), #376 (pointer phis),
#377 (provenance-preserving havoc), #360 (memory-dependent loop counting),
#173 (resource accounting).
