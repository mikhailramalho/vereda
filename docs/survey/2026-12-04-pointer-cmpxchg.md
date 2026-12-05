# Pointer-valued kernel cmpxchg assembly

Issue: #911. Base: `25febe36d7aedef77d4ed599212eefa073e4e3b8`.

The existing x86 assembly recognizer handled integer cmpxchg but rejected
pointer-valued old and replacement operands. CIL can describe the memory
slot as an integer word even though the operands and result are pointers.
The new case emits a strong, pointer-typed LLVM cmpxchg and returns its old
value. Success and failure use sequentially consistent ordering, matching
the existing integer lowering. The walker's existing pointer comparison
and conditional store preserve pointer values and compare addresses for
integer-origin pointers; no pointer arithmetic through integers is added.

Recognition requires the existing cmpxchg instruction shape, exact
`={ax},=*m,r,0,*m` constraints after clobber removal, equal old/new pointer
types, default address spaces, and instruction width equal to the actual
DataLayout pointer width. The memory element must be that pointer type or
an integer of the same width. Operand modifiers remain unsupported: the
shared scanner normalizes their spelling, but a source-register modifier
can select an invalid register width. The pointer case therefore rejects
all braced operand modifiers before lowering. Integer recognition retains
its previous conditions.

The positive regression covers pointer and integer views of a slot,
success and failure, the returned old value, null and function pointers,
an expected pointer reconstructed from a volatile integer, and preservation
of arbitrary raw bits after a failed exchange. False-assertion controls
check both old-value and conditional-write semantics. Unsupported controls
cover memory-width mismatch, a wrong source-register modifier, and a
nondefault pointer address space.

Both 64-bit and 32-bit positive programs compile and run natively. The
32-bit run initially hit sandbox SIGSYS and passed outside that sandbox.
Both native false controls abort on their assertions. The `%k2` source
register control fails native compilation, as expected for cmpxchgq with
a 32-bit source register. The unsupported address-space case is an IR
recognizer control, without a native execution claim.

The exact-base binary returns UNKNOWN on all three new semantic controls.
The final focused selection passes 11 tests. The full Vereda selection has
1,971 tests: 1,970 passed and one skipped, in 121.74 s. The imported
assembly/atomic selection has 43 tests: 12 passed and 31 skipped, in 2.33 s.
Builds and tests use CPUs 30-39 and at most eight workers on this machine.
The source and binaries are frozen before measurement. The exact base is
rebuilt in the same build directory with the same CMake cache and flags,
then saved separately before restoring and rebuilding the candidate. Only
the modified loader source differs; unchanged library objects are reused.

## Fixture audit

The actual workflow default in `.github/workflows/benchexec.yml` is
`55691fcec091b80732d047a59aca1a37ac2453c8`. The original refusal corpus
contains five unique LP64 sources and nine pointer cmpxchg calls, rather
than the issue's earlier four-source count. Prepared IR changes those nine
assembly calls to nine pointer-typed cmpxchg instructions, with counts
1/2/2/2/2 across the five sources. The full source names and exact hashes
are recorded in issue #911's audit comment.

| Source | Sites | Workflow source blob |
| --- | ---: | --- |
| Linux 4.2 speakup | 1 | `91b0cea6ec01ef23da38e1ff72390e22cff77969` |
| Linux 4.2 xpc | 2 | `362855092f9454371e93167a0c848b4ecb16f33f` |
| Linux 3.4 xpc | 2 | `cac0adfc90f8c28fcf58aca7d413ed9944c1ab05` |
| Consumption xpc main | 2 | `99812de43935ba0ee37cee86fa1d11195a82d7e0` |
| Consumption xpc sequence | 2 | `155ad0a081c137de259ac82942cd2eb094adb121` |

The official remote used by the workflow is
`https://gitlab.com/sosy-lab/benchmarking/sv-benchmarks.git`. Its symbolic
HEAD resolves to `033f2a20c9384f79225e98d060a7b3719d5a66e7` on 2026-12-04.
All five source blobs, their metadata, and the property match the workflow
pin exactly. No relevant upstream fix is present. The GitHub mirror has a
different HEAD and was checked separately; its changes are not used to
characterize the workflow's upstream or measurements. Measurements use
the workflow-pinned fixtures without editing them.

## Measurements

The historical 18 guardrails use frozen SV-Benchmarks revision
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25`, retaining their existing flags.
Pairs alternate base/head order by task, with three workers on CPUs 30-32,
a 200 s wall cutoff and a 6,000,000,000-byte address-space limit. The five
original tasks use LP64 and the unreach-call property, a 60 s wall cutoff,
a 4 GiB address-space limit, and three workers on the same cores. No own
build or correctness suite overlaps either measurement stage.

All 18 guardrail pairs complete: ten FAILED and eight SUCCESSFUL on each
binary, with no verdict changes or censored pairs. Aggregate CPU is
1,269.30 s at base and 1,281.28 s at head (ratio 1.0094). The largest paired
CPU ratio is 1.0833 and RSS ratio 1.0294. These are diagnostic shared-host
measurements, with other agents on disjoint cores and other host activity
uncontrolled; they do not establish a stable performance change.

| Guardrail | Base CPU s | Head CPU s | Head/base RSS |
| ---: | ---: | ---: | ---: |
| 1 | 95.50 | 93.91 | 0.9985 |
| 2 | 86.81 | 88.72 | 0.9929 |
| 3 | 89.58 | 88.06 | 1.0042 |
| 4 | 94.47 | 94.93 | 1.0150 |
| 5 | 104.83 | 104.74 | 0.9694 |
| 6 | 101.58 | 102.62 | 1.0294 |
| 7 | 99.73 | 108.04 | 0.9913 |
| 8 | 113.23 | 101.97 | 1.0159 |
| 9 | 1.32 | 1.35 | 1.0058 |
| 10 | 0.95 | 0.92 | 1.0045 |
| 11 | 112.97 | 121.01 | 0.9762 |
| 12 | 13.45 | 13.32 | 1.0055 |
| 13 | 100.53 | 101.58 | 1.0062 |
| 14 | 9.64 | 9.54 | 0.9412 |
| 15 | 82.50 | 83.14 | 0.9972 |
| 16 | 7.03 | 7.22 | 1.0107 |
| 17 | 77.44 | 77.78 | 0.9984 |
| 18 | 77.74 | 82.43 | 1.0022 |

All five original tasks time out after 60 s on both binaries, without a
verdict. Those ten runs are censored and provide no speedup or full-task
verification gain. Prepared-IR evidence demonstrates that the nine target
sites lower, not that the full walks reach or solve those sites within the
screen. The isolated regressions establish the new operation's semantics.
Issue #933 tracks profiling and eventual full-task progress for these five
original tasks; this patch addresses the unmodified pointer cmpxchg sites
in #911. The earlier umbrella issue #300 is already closed.

Follow-up issues: #933.
