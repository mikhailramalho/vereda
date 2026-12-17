# Shared byte memory for finite SC threads (#49, step 3a)

The December 11 concurrency-verifier survey and the December 16 finite-thread,
coverage, prefix and synchronization surveys define the starting point. This
change extends their existing guarded event ledger and eager SC source-clock
encoding. It introduces no schedule bound or alternative concurrency engine.

## Locations, values and read sources

Every ordinary shared load/store is represented by byte events at its source
object/offset pointers. Locations compare symbolically, rather than requiring
identical terms and scalar types. Each byte carries its ordinary memory data and
pointer-object provenance. The memory stage splits stores and reconstructs
loads, including integer-address conversion and pointer provenance, using the
same operations as sequential memory. Symbolic byte reads flush cached concrete
bytes before consulting arrays. Threaded objects retain their source byte
storage instead of word or field projections, so event locations and initial
memory use the same coordinates.

All bytes of one LLVM access share its instruction clock. Failed CAS keeps both
the data and provenance of every observed byte. A read chooses its initial byte
or an enabled aliasing write strictly before that clock. Every other aliasing
write before the read must be no later than its chosen source. Aliasing accesses
involving a write in different threads have distinct clocks. Thus a full-width
read cannot mix bytes from opposite sides of an indivisible full-width write,
while partial writes replace exactly their overlapping bytes. RMWs observe the
predecessor and write all their bytes at that same clock; they cannot source
themselves. When every location is concrete and every overlap covers exactly the
same whole access, the backend coalesces each access into one cell. All bytes
then have the same latest source, so this is equivalent to the byte constraints.
Any symbolic location or partial overlap retains the byte encoding. There is no
data-shape or runtime threshold in this choice.

Synchronization state retains its separate namespace and its existing whole-
state encoding.

The shape of a global is irrelevant to this rule: constant and symbolic array
indices, nested struct fields, overlapping character accesses and pointers
stored in either global or heap memory use the same byte events. A decoded
shared pointer receives a guarded definitional object/offset name before later
address calculations. This adds no possible values or read sources.

## Heap and conservative admission

Malloc and calloc retain the ordinary allocator's failure, size, identity and
layout semantics. Each allocation records its enabling guard and instruction
clock. Initial heap bytes have the ordinary garbage or zero representation;
program stores always become events. Initial byte sources are resolved after all
workers and allocations have been collected, so main observations of worker-
allocated calloc storage see the initialized zeros rather than an early
construction snapshot. A shared access must be wholly within an initialized
global or a successful heap allocation whose clock precedes the access. This
includes allocations performed by workers and pointers published through shared
cells. Heap-containing threaded programs also defer ordinary integer-address
decoding until all allocations are known. Definitions use the ordinary decoder
with no last-thread path facts and allocation predicates at the conversion
clock. A heap row becomes visible only after its allocation; unused
nondeterministic addresses therefore remain harmless. Internal join/return
variables are object/offset variables constrained to actual returned pointers,
rather than address guesses over an incomplete object set. Argument and pointer-
store domains are checked against the final object set, which permits forwarding
a worker allocation through another create. Initial byte reads are resolved
without the final constructed path's context or facts.

Invalid or unproved admission predicates refuse the SC construction after
consistency constraints are installed; they are never assumptions used to
certify TRUE.

Automatic storage cannot escape through arguments, results or shared pointer
stores. Raw mutex storage and partial or unresolved aliases of opaque pthread
handle cells remain outside admission. Handle copies extend the opaque-cell
ledger to a fixed point; their aliases cannot expose internal numeric
identities. Heap-backed handle initialization remains outside this data-memory
step. In particular, symbolic pointers cannot bypass the handle audit and
observe the verifier's internal numeric identities. RMW writes receive the same
storage and pointer-domain checks as stores.

Free/realloc, bulk memory intrinsics, unsupported thread operations, weaker
atomic orders, race checks and concurrent memory-safety properties retain
UNKNOWN. Scheduling allocation before admitted accesses is a reachability-domain
obligation, not a concurrent lifetime or memory-safety result. Existing finite
thread coverage, process-exit, atomic-region and independent pre-spawn FALSE
fallback rules remain in force.

## Validation

Thirteen new safe/false pairs cover symbolic array and struct indices,
overlapping byte/full-word accesses, calloc objects passed as worker arguments
and returned through joins, heap pointer chains published through globals,
symbolic pointers to distinct objects, worker allocation/publication (including
untouched zero bytes), symbolic-index RMWs, pointer CAS failure, heap addresses
carried as integers, heap join results, forwarding a worker allocation into
another worker, and path-independent initial reads. Six admission tests cover
stack-pointer publication, symbolic out-of-bounds accesses, mutex-byte aliases,
original/copy handle aliases, and heap-backed opaque handle initialization. The
native harness compiles every SC C source with ASan/UBSan and forces each false
twin's worker-before- observation schedule.

The imported selection adds 24 CORE cases: 22 pointer/aggregate counterexamples
and two mutex-protected safe siblings. Native sanitizer replays force the writer
between main's store and observation in every new imported FALSE case. Barriers
order the native C accesses without changing the imported callback operations or
assertions. Locked siblings use the existing completed-worker replay. Imported
program bodies and expectations are unchanged.

The initial longer heap-chain fixture exceeded the 60-second measurement limit.
Its final version keeps local aliases during setup and still traverses the
shared heap pointer chain in the worker. Timeouts remain inconclusive; there is
no runtime-dependent encoding or verdict policy.

The 386 imported executions were measured against the main binary at 60
seconds each, with an 8 GiB verifier cap.

| Binary | TRUE | FALSE | UNKNOWN | No verdict | Builtin skip | Timeout |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Main | 41 | 44 | 88 | 211 | 1 | 1 |
| Change | 43 | 66 | 64 | 211 | 1 | 1 |

All 24 changed answers agree with their expectations and native replays. The
existing no-verdict and skipped results are not proofs.

The same first 60 active YAML unreach-call tasks in sorted pthread
directory/name order as the earlier surveys were measured, excluding pthread-wmm
and respecting each task's data model. No additional tasks were swept.

| Binary | Correct TRUE | Correct FALSE | UNKNOWN | Timeout | Compile error | Wrong |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Main | 2 | 3 | 31 | 23 | 1 | 0 |
| Change | 2 | 3 | 29 | 25 | 1 | 0 |

Wrong-answer names: none. Singleton and singleton_with-uninit-problems move from
unsupported UNKNOWN to timeout; no answered verdict changes in this sample.
Atomic-qual-cast remains the compiler error. Butterfly remains TRUE with whole
cells. Summed task times are main 1425.676 seconds and change 1560.039 seconds;
these local shared-machine measurements are guides only.

The final owned suite halves pass 3,571 and 3,570 executions: 6,880 passed, 261
existing expected skips, and no failures. Native validation covers 186 SC C
fixtures and 30 imported replays, all with ASan/UBSan. The final 708-execution
concurrency regex passes with no failures, using 60-second limits for imported
runners and normal limits for owned tests. Its longer atomic CORE cases also
pass. Complete ctest summary lines and each before/after result are recorded in
REPORT.md. Exported violation witnesses were not independently validated.

The main merge preserves finite clock domains, balanced atomic intervals,
no-trace await loops and POSIX synchronization alongside symbolic byte events.
Local-source pruning and forwarding now require aliasing; both initial-value
paths exclude later enabled aliasing local writes. Coalescing remains before
all SC constraints, and source clocks use the narrowed clock width while every
event retains its range constraint. Four safe/false pairs exercise disjoint
local stores and initial reads in ordinary, atomic, mutex and heap cases at
32 and 64 bits; native replays confirm every false twin (32-bit via qemu-i386).
The clock-rank test and the 543-test concurrency selection finish without
failures (384 passed, 159 expected skips). The full suite under an address-space
cap records 7,176 passes, 247 expected skips and nine failures. Eight sanitizer
replays pass when the cap is removed; the remaining test passes under the cap
after its frontend invocation is given the configured verifier binary.

Follow-up issues: none
