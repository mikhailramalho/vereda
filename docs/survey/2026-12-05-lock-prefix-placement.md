# Check LOCK where it executes

Issue: #942. Base: `25febe36d7aedef77d4ed599212eefa073e4e3b8`. This change is
independent of pending #929 and #943.

This entry records the first implementation at `a889a470`. Later cache and
pointer-guard validation is recorded in
[the follow-up survey](2026-12-05-lock-marker-cache.md).

The inline-asm normalizer used to erase LOCK before matching a template.
Consequently LOCK MOV, register INC, BSWAP, fences and no-ops could acquire
ordinary sequential semantics. A later LOCK SETE was also hidden behind an
otherwise supported memory INC. Those programs do not execute that way.

The loader now associates each active LOCK with its next instruction. Labels
and ignored metadata sections preserve a pending text prefix; prefixes
physically inside ignored sections have no effect on text. Only recognized
memory INC/DEC, ADD/SUB, XADD, XCHG, CMPXCHG and bit-operation forms pass this
check. Constraint operands identify the memory destination, not a memory
clobber. Widths must fit the existing lowering. Duplicate, dangling and
unrecognized prefix forms remain unsupported. This is a conservative model
boundary: an unsupported width or template can still be valid native assembly,
such as INC of the low four bytes of a long object. No additional atomic
operation is implemented here.

An unsupported active LOCK gets a void call immediately before the original
assembly. The walker reports UNKNOWN only if that marker is reached; the
original operands, result and assembly remain intact. The helper is a fresh
external function without optimistic attributes. A private module registry
records its identity, so a same-name pure declaration or user definition
cannot inherit its meaning or erase the call. Input registry metadata is
cleared before helpers are created. The IR query tolerates null entries when
pruning removes a generated helper. Unknown calls already prevent loop
summaries from skipping this marker.

Native controls use Clang/LLVM 23.1.6 at -O0 on both LP64 and ILP32. Seven
forms compile successfully and then raise SIGILL on each ABI: memory MOVB,
memory INC followed by LOCK SETE, register INC, register BSWAP, NOP, a
dangling LOCK and MFENCE. Compilation alone would miss these failures. The
exact-base verifier reports SUCCESSFUL for all fourteen cases; the candidate
reports UNKNOWN. Valid memory INC/SETE, XADD, XCHG and successful and failed
CMPXCHG execute successfully on both ABIs. Active pending LOCK across metadata
and ignored LOCK inside metadata also retain their effects.

Regression controls cover reached and unreachable invalid assembly, a loop
containing invalid assembly, same-name pure declarations and definitions, a
forged input registry and a live call after pruning a helper. The last control
produces an actual null registry entry in prepared IR and remains SUCCESSFUL.
An existing partial-width test keeps its UNKNOWN verdict with the new earlier
diagnostic.

Validation used local CPUs 30-39 and at most eight workers. The final focused
selection passed all 31 configurations in 1.91 seconds. The full Vereda
selection contained 1993 tests: 1992 passed and one existing test was skipped,
in 122.71 seconds. The imported asm/atomic selection contained 43 tests: 12
passed and 31 were skipped, in 2.39 seconds. All-target build and suites
completed before timing. An initial run omitted unit-test executables; the
final all-target run supersedes it. The base and candidate use identical build
flags and byte-identical model bitcode.

The historical screen uses three local workers pinned to CPUs 30-32,
alternating base/head order, with a 200-second wall cap and a 6 GB address
space cap per execution. Other agents use disjoint cores on the same host.
These timings are shared-host diagnostics, not an isolated performance claim.
No own build, test or other measurement overlaps the screen. All 18 pairs
completed with matching verdicts: ten FAILED and eight SUCCESSFUL per binary.
Total CPU time was 1252.61 seconds for base and 1261.74 seconds for the
candidate. The largest CPU ratio was 1.1044 (uthash). The largest RSS ratio
was 1.1369 (gcd_1+newton_2_5), above the 10 percent review threshold. A
head-first reverse repeat of that task completed successfully for both
binaries: CPU 100.30/99.96 seconds and RSS 301956/301244 KiB (base/head). The
RSS ratio was 0.9976, so the initial increase did not reproduce. A
reverse-order uthash repeat completed SUCCESSFUL for both binaries: CPU
77.74/85.42 seconds and RSS 535552/526892 KiB (base/head). The CPU ratio was
1.0988. This broadly reproduces the initial roughly ten percent CPU increase.
Summed solver times were 74.942/82.347 seconds and walk times 2.786/3.037
seconds in that control. This observed cost remains explicit; no stable
speedup is claimed. All eighteen prepared IR modules are byte-identical
after removing the driver prelude and temporary ModuleID. This does not
prove final solver-query identity or explain the cost. Frozen source,
binary and model hashes matched after the screen.

| Case | Verdict | Base CPU s | Head CPU s | RSS ratio |
| --- | --- | ---: | ---: | ---: |
| 1 | FAILED | 95.58 | 93.53 | 1.0129 |
| 2 | FAILED | 86.77 | 88.35 | 0.9837 |
| 3 | FAILED | 89.49 | 87.72 | 1.0159 |
| 4 | FAILED | 94.94 | 95.15 | 0.9823 |
| 5 | SUCCESSFUL | 104.83 | 105.10 | 1.1369 |
| 6 | SUCCESSFUL | 101.89 | 101.93 | 1.0409 |
| 7 | FAILED | 99.74 | 99.53 | 0.9899 |
| 8 | FAILED | 100.79 | 101.17 | 0.9985 |
| 9 | SUCCESSFUL | 1.31 | 1.37 | 1.0046 |
| 10 | SUCCESSFUL | 0.93 | 0.92 | 1.0053 |
| 11 | FAILED | 111.36 | 111.55 | 0.9402 |
| 12 | FAILED | 11.47 | 11.49 | 1.0156 |
| 13 | FAILED | 99.87 | 101.14 | 0.9950 |
| 14 | FAILED | 9.46 | 9.58 | 1.0625 |
| 15 | SUCCESSFUL | 82.25 | 82.83 | 1.0066 |
| 16 | SUCCESSFUL | 6.90 | 7.29 | 0.9949 |
| 17 | SUCCESSFUL | 77.70 | 77.69 | 0.9859 |
| 18 | SUCCESSFUL | 77.33 | 85.40 | 0.9984 |

The workflow defaults to SV-COMP revision
`55691fcec091b80732d047a59aca1a37ac2453c8` from the official GitLab remote. On
2026-12-05 its symbolic HEAD was main at
`033f2a20c9384f79225e98d060a7b3719d5a66e7`. This is a verifier-side recognizer
correction with native controls, not an upstream fixture fix or a claim to
solve additional full SV-COMP tasks. All eighteen historical input blobs match
their recorded revision `f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25` exactly.

The original harness did not retain the per-pair assignment within CPUs 30-32.
Both reverse controls explicitly used CPU 30 for both binaries; their original
assigned cores cannot be reconstructed honestly. The future harness now writes
the actual inherited affinity before executing each command and records the
core in each CSV row. Existing logs are preserved.

Integration note: #943 changes the normalizer signature used here. Its review
follow-up must preserve the two-argument caller through an optional sidecar
pointer; a prospective combined build is required before merging. This branch
stays based directly on main.

Follow-up issues: #945 tracks the observed uthash CPU cost and its cause.
