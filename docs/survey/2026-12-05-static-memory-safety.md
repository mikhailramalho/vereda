# Static memory-property proof

Issue #904 asks whether prepared IR can establish memory safety or cleanup
before a symbolic walk. The sufficient proof now accepts scalar computation and
direct accesses to private fixed stack objects. It answers only valid-memsafety
and valid-memcleanup, independently of termination and assertions; uncertainty
takes the normal walk.

Base: main 25febe36d7aedef77d4ed599212eefa073e4e3b8. Local Release build: GCC
15.2, LLVM 23.1.6, camada 0.27, mimalloc 3.7.0, default Bitwuzla. Builds/tests
use CPUs 10-19 and at most ten workers. Timings use three workers, each
serializing base/head on one core, with no own builds or suites running
concurrently. Other agents use disjoint cores on this shared host, so modest
timing differences are diagnostic.

## Proof boundary

Every direct defined scalar callee and every block is checked, including
recursive calls. Allocations must be in the entry block, have count one and
address space zero, and contain a scalar of at most 128 bits or a byte array.
Nonzero extents must fit the target pointer width and PTRDIFF_MAX. Scalar widths
are bounded before DataLayout computes their sizes; byte arrays require
allocation stride one and need no multiplication. Only 32/64-bit integral
pointers are supported.

Loads/stores must use the alloca itself, transfer scalar nonpointer values, fit
completely, and request alignment guaranteed by the allocation. Pointer
contents, GEPs, pointer casts/escapes, lifetimes, atomics, accessed globals,
heap operations and unknown calls fall back. Constructors/destructors, ifuncs,
assembly and hidden function personality/prologue/prefix data also prevent the
proof. No general offset or provenance inference is attempted.

Scalar nondeterministic declarations and pure memory-free scalar LLVM intrinsics
are allowed. Defined library overrides are not trusted. The exact
__vereda_uninitialised marker is allowed only on a validated local: the walker
treats it as a no-op. Its captures annotation is permitted, but parameter ABI
attributes such as byval are rejected. Other check/helper names are rejected
even with empty bodies. LLVM 23 already rejects non-byte i8 ABI alignment; the
explicit stride guard documents an invariant, not a reachable benchmark
correction. Tests also allow unusual preferred alignment that retains byte
stride.

The driver validates options before the shortcut. Dump and explicit
uninitialized-check requests retain the ordinary output path. A witness request
does not disable a TRUE proof: successful verification writes no violation
witness. The boundary regression checks both a file path and standard output.
Solver
availability uses the factory's CAMADA_HAVE feature macros without constructing
a solver, preserving unavailable-backend errors. Existing
termination/no-overflow shortcuts use the same successful-result printer.
The library-name table is constructed once per proof, rather than per call.

## Original revision and corrected premise

Action run 47245510813, Vereda ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4, reports
SV-benchmarks 55691fcec091b80732d047a59aca1a37ac2453c8. The original and current
CI category/task/dependency parser ASTs match. The original memory manifest
contains 6,468 unique property/task pairs, 6,440 YAML files, 3,205 expected true
and 3,263 expected false; all inputs were present.

The issue's sizing regex suggested memory-free code. Actual prepared IR retains
accesses in all 79 expected-true termination-memory-alloca tasks, including
b.02-alloca. The approved scope therefore became constant-zero-offset
fixed-stack accesses, not a claimed set of 38 memory-free promotions or a
reconstructed original 52-task subset.

Current upstream 033f2a20c9384f79225e98d060a7b3719d5a66e7 changes 53 of 12,968
selected YAML/input/header/property dependencies: 50 weaver sources, two
coreutils YAML files and stb_1.i. No category set or selected property file
changes. The coreutils seq_cmp_antisymmetry_cover tasks change true to false
(valid-memtrack). stb_1.i adds a missing free on allocation failure;
representative weaver changes replace atomic sections with pthread mutex calls.
Current expansion has 6,471 tasks, adding stb_1_memtrack and two weaver
wraparound tasks.

All accepted tasks, 79 alloca targets and eight mandatory false controls retain
their source/data-model dependencies. A separate current-HEAD audit prepares all
56 changed, added or relabeled tasks and rejects every one, including both
corrected false labels and the new false memtrack task. This is a changed-case
audit, not a second complete upstream run.

## Acceptance and tests

The test executable calls the production analysis on already-prepared IR,
without preparing twice or adding a product flag. Each audit worker has 4 GiB
address space, 60 seconds wall and 256 MiB per output file; full IR is deleted
after hashing. Preparation/resource failures are unproved, never successful
property evaluations.

The 20-task pilot accepts 19 true tasks. The 200-task pilot accepts 50,
including 49 of the 79 alloca tasks. The complete 6,468-task audit accepts 69
expected true and zero expected false: Arrays 49, Heap 18, Other 1,
DeviceDriversLinux64 1. Another 6,396 fall back. Three ldv-linux inputs fail
compilation, as in the original sizing report; they do not evaluate a false
claim. No audit times out. No cleanup task is accepted by this slice.

Actual runs confirm all 69 accepted tasks return SUCCESSFUL through the shortcut
and all eight mandatory false controls return FAILED through the walk. Direct
units cover both data models, alignment, extent/PTRDIFF limits, huge arrays,
pointers, lifetime/free/unknown calls, constructors and nested calls. Driver
tests cover property/option/backend boundaries and dump/witness fallback. Final
own suite: 1,965 pass, one known-bug skip. Imported allocator/memory sample: 68
pass, 52 known/unsupported skips, no failures.

After the stride guard, the suites, all 69 positives/eight negatives and 56
current variants pass again. All 77 prepared-IR hashes match the original audit
when compilation directories are held constant and random ModuleID lines are
excluded. Different run directories otherwise change DIFile metadata only.
Finite-bound safety may already succeed on the baseline, so a failed new
shortcut expectation is not presented as a verdict correction.

## Target workload

The reproducible workload is the 49 accepted alloca tasks, with frozen YAML data
models/property, incremental BMC, 60 seconds and 4 GiB per run.

| Build | Successful | Censored at 60 s | Other errors |
|---|---:|---:|---:|
| Exact-main base | 11 | 38 | 0 |
| Final head | 49 | 0 | 0 |

Head wall range is 0.166-0.267 seconds including compilation, summed wall 8.247
seconds, summed CPU 5.65 seconds, peak RSS at most 46.723 MiB. Wall includes
process-wait polling latency. b.02-alloca changes from a 60.005-second cutoff to
SUCCESSFUL in 0.166 seconds. This establishes 38 additional answers in this
subset at the cutoff, not an uncensored overall speedup or an exact overlap with
the original unspecified 52 tasks.

An initial harness lost core permits after empty GNU-time output on a cutoff.
Its idle controller was stopped after verifying no descendants. Only one fully
completed baseline sample was retained; missing samples and all final-head
samples were measured again. That retained base and its new head use the same
core but different stages. The other 97 samples are final-stage measurements;
interrupted-stage partial logs are excluded.

The repaired harness uses three fixed core buckets, own-process-group cleanup,
per-run and overall deadlines, a 256 MiB file cap and a disk guard. Both timing
harnesses pass six-run forced-cutoff self-tests. Censored CPU/RSS never enter
sums or ratios; reliable descendant accounting remains #173. No extra file/disk
limit was reached; the largest target log is below 0.72 MiB, with no surviving
target processes.

## Historical eighteen guardrails

Fixtures remain f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25. First 17 retain YAML
data models and unreach-call; uthash retains its historical host model and
default property. Runs use 200 seconds, 6 GB and three workers. Every pair
completes with the same verdict: ten FAILED, eight SUCCESSFUL. No cutoff, error
or file limit occurs. No case crosses tests/bench.py's 1.5x plus 2-second wall
or 200-MiB RSS margins.

Cells give base/head; wall and CPU are seconds, RSS is MiB. F/S means both
FAILED/SUCCESSFUL.

| Task | Wall | CPU | RSS | Verdict |
|---|---:|---:|---:|---|
| P40 | 98.63/96.22 | 98.37/95.95 | 783.4/783.9 | F |
| P41 | 88.69/90.35 | 88.47/90.11 | 774.5/776.9 | F |
| P44 | 91.70/89.70 | 91.47/89.45 | 765.6/767.0 | F |
| P47 | 97.38/97.12 | 97.04/96.85 | 801.2/802.7 | F |
| g25 | 105.35/105.40 | 105.08/105.14 | 272.5/271.6 | S |
| g35 | 101.99/101.78 | 101.73/101.55 | 312.6/312.7 | S |
| g37 | 106.88/105.44 | 106.58/105.16 | 236.7/237.7 | F |
| coral | 107.30/108.89 | 106.98/108.60 | 891.0/892.4 | F |
| hard46 | 1.52/1.47 | 1.47/1.43 | 137.7/138.3 | S |
| hard76 | 1.02/1.07 | 0.96/1.03 | 129.9/129.9 | S |
| lazy | 114.43/112.06 | 114.08/111.73 | 275.0/262.1 | F |
| log | 12.86/12.81 | 12.81/12.74 | 228.5/227.8 | F |
| poly | 101.42/99.03 | 101.13/98.71 | 688.5/679.5 | F |
| soft | 8.89/8.89 | 8.81/8.82 | 162.1/172.1 | F |
| fib | 85.57/85.20 | 85.36/84.99 | 315.8/308.9 | S |
| hard172 | 6.69/6.64 | 6.65/6.59 | 143.5/135.6 | S |
| fermat | 72.46/71.56 | 72.21/71.30 | 737.4/737.0 | S |
| uthash | 92.41/95.99 | 92.20/95.76 | 511.1/510.4 | S |

P40/P41/P44/P47 are Problem05 labels 40/41/44/47 with token_ring 02/01/02/01.
g25/g35/g37 are gcd_1+newton_2_5, gcd_1+newton_3_5 and gcd_2+newton_3_7. coral
is coral-benchmark20; hard46/76/172 identify hardness file suffixes (kloop
100/50/100). lazy is btor2c-lazyMod.brp2.4.prop1-func-interl. log/poly/soft are
log_5, poly_8_8_8_thresh_3 and softmax_7 unsafe networks. fib is
cs_fib_longer-1, fermat is fermat1-ll_valuebound20, uthash is
uthash_SFH_test9-2.

Summed CPU is 1,291.40/1,285.91 seconds. Uthash's +3.9% CPU (92.20/95.76
seconds) is the largest increase on a run over two seconds; hard76 is +0.07
seconds (+7.3%). The largest RSS increase is softmax's 10.0 MiB (+6.2%). These
modest shared-host changes do not establish a stable regression or speedup. The
new analysis runs only for selected memory properties, so these
reachability/default-property cases retain their walk path.

## Deferred work

Thirty alloca tasks and every cleanup task still use the walk; 28 of those
alloca tasks retain dereference-check helpers, often in string routines. #941
records constant offsets, fixed globals, pointer-parameter callees and
memory/lifetime summaries, with sound fallback and complete false-task audits
required. Unknown declarations receive no attribute-only exemption.

Follow-up issues: #173, #941.
