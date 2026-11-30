# Memory safety and leak checking

## Current implementation and probes

Inspected the memory, walker, IR preparation, checks, witness and property-file
paths after #254/#255, and ran probes with the LLVM 23.1.6 Release binary used
for #256. The standard-forwarding change does not change memory semantics.
This is an investigation, not an implementation of memory checks.

The useful foundation is already present: pointers carry an object id and byte
offset; `Memory::Object` records size, allocation existence, alignment and
exposure; `State` stores bytes and pointer provenance; branch and return joins
merge memory states. Existing allocation guards distinguish failed malloc and
overflowing calloc from successful allocations. There is already a check/trace
pipeline and native support for writes into constant objects.

The missing foundation is object lifetime. `free` and `llvm.stackrestore` are
no-ops in `Walker::memoryFunction`, lifetime intrinsics are ignored, and return
does not invalidate a frame's allocations. Objects do not distinguish heap,
stack, globals and function addresses. Allocation `exists` is immutable metadata,
not a live/dead predicate at each program point. General loads and stores are
unchecked; `--no-pointer-check` currently controls only writes into constants.

Seven small real-C probes were compiled with the frontend and run with
`--force-malloc-success`. Null read, one-element heap overflow, use-after-free,
double free, freeing a local variable, an unfreed allocation, and a valid
allocate/write/free control all returned 0 and `VERIFICATION SUCCESSFUL`.
Volatile loads/stores kept the first three accesses in the compiler IR. These
are results in the existing assertion mode, not claims that the tool supports
a memory-safety property. The existing three-line valid-memsafety property file
correctly returns error 6 as unsupported. A separate nonvolatile probe,
`int *p = 0; int unused = *p; return 0;`, contains the null load in compiler
IR but becomes only debug records and `ret i32 0` after preparation. Thus
preserving accesses is a demonstrated requirement, not just a possible risk.

## Properties are distinct

The [SV-COMP definitions](https://sv-comp.sosy-lab.org/2026/rules.php#properties)
separate valid-deref, valid-free, valid-memtrack and valid-memcleanup.

For an access of `n > 0` bytes at `(object, offset)`, the starting predicate is
that the object exists and is live data memory, `offset <= size`, and
`n <= size - offset`, all compared unsigned without truncating an oversized
length. Subtraction after the first comparison avoids wrapping `offset + n`.
Null, stale pointers and nonzero accesses through one-past pointers fail. Function
address objects are not readable data objects. Zero-length library operations
need their own policy rather than an unconditional dereference check. Pointer
address recovery and object-0 handling must be shared with the current memory
semantics; symbolic pointers must not be checked only on their constant branch.

Valid free permits null; otherwise it needs a live heap object at offset zero.
A successful free changes liveness only in that path's state. Realloc must
validate its original pointer at entry, even on an allocation-failure path;
relying on the current model's eventual free would miss that case. Its successful,
failed, null-pointer and zero-size paths need separate regression coverage.

Memcleanup requires deallocation before termination, including allocations that
remain reachable. Memtrack instead asks whether every allocated block remains
tracked throughout execution. Roots include pointer-valued program variables on
the call stack and globals; interior and one-past pointers count, and reachable
blocks can themselves hold pointers to other blocks. An unreachable cycle is
still a leak. Freed objects cannot carry reachability to live allocations.

The exit-only description of memtrack in `docs/plan.md` and #32 is therefore
incomplete. Checking only main's final memory would miss a lost allocation on
a nonterminating path. The current issue text should be corrected when that work
starts; this investigation does not edit GitHub issues.

## Implementation sequence

1. **Path-local lifetime and valid-free (#30).** Add immutable object kind,
   allocation site and stack-frame ownership. Put mutable liveness in
   `memory::State`, so `Memory::ite`, return joins and incremental checkpoints
   preserve it. An object-id-indexed SMT array is one candidate that avoids
   merging a vector of every object at every join. Update allocation/free and
   add a dedicated check kind. Check null, interior, stack/global, double and
   conditional frees, symbolic aliases, allocation failure, zero-size allocation
   and realloc. Preserve the first violation before restricting continuation to
   valid paths; do not assert validity globally and erase earlier failures.

2. **Valid dereference and stack lifetime (#29).** Check loads, stores, atomics,
   source and destination ranges of memcpy/memmove, memset destinations, and
   direct string fast paths. Also audit varargs helpers, scanf, byval copies and
   all paths that bypass ordinary LLVM load/store dispatch. Keep memory validity
   predicates in memory and source-location/property emission in the walker;
   avoid one property per implementation byte of a bulk operation. Expire stack
   objects at function return, lifetime end, stackrestore and nonlocal exits.
   Function-return handling alone does not cover source-level use-after-scope;
   O0 input cannot be assumed to contain every needed lifetime marker.

3. **Termination-time cleanup (#31).** Use live heap objects at each actual
   termination point, with the termination guard and allocation site in the
   check/trace. Cover main returns, exit variants and the chosen abnormal-exit
   policy, and run registered cleanup handlers where modeled. Do not call an
   unwinding cutoff a termination. Entry currently discards the returned frame,
   and exit/abort simply end the path, so both need explicit hooks. A plain
   allocation/free example should be the first end-to-end feature, before
   tracking whether leaked memory remains reachable.

4. **Continuous allocation tracking (#32).** Preserve source variable roots
   across mem2reg/SROA, updates, scope changes and returns. Historical encoder
   bindings are not roots: an overwritten SSA pointer must stop keeping an
   allocation alive. Compute path-dependent reachability using current pointer
   values and valid offsets, and check after events that can lose a root/edge.
   The existing `Memory::pointers` is useful infrastructure for unknown-call
   havoc, but its may-target graph includes historical stores and both arms of
   choices without edge guards. Reusing it directly for leak proofs would hide
   leaks. Exact guarded reachability (or a conservative UNKNOWN fallback) is
   needed, not just an unguarded host-side graph walk. Test overwritten roots,
   local pointer returns, one-past roots, cycles, copied pointer bytes, conditional
   aliases, and pointers in freed storage.

## Cross-cutting work and acceptance criteria

IR preservation is a correctness prerequisite for the first dereference work.
`stripUBAssumptions` removes
inbounds/non-null/dereferenceable assumptions, but mem2reg, SROA and InstCombine
can still remove or transform memory operations and allocations. Audit the
prepared IR with failing plain-C tests, including nonvolatile unused reads,
dead writes and allocations; insert durable safety checks before transformations
where needed, or use a restricted preparation pipeline for memory properties.
Do not assume stripping flags alone preserves every invalid access.

Loop summaries currently walk a nondeterministic iteration and retain its checks.
Safety mode must validate that both those checks and the bulk effect preserve
first-error semantics. Initially declining summaries in memory-safety modes is
a reasonable correctness baseline. Quantify the performance cost before
re-enabling summaries. Symbolic-size copying remains unsupported in some valid
programs, notably realloc, and limits coverage without implying a false proof.

The environment and library models also need attention. Main's argv currently
comes from fresh arguments, not a modeled valid argv object graph. Calls without
bodies havoc contents but have no allocation/deallocation contract. Such calls
must be modeled, conservatively handled, or produce UNKNOWN when their missing
effects prevent a memory proof. Audit real library allocation ownership too:
stdio models allocate FILE objects, so closing/reopening and process cleanup
must not produce artificial leaks. Start with standard malloc/calloc/realloc/free;
allocator variants and external API contracts can expand coverage afterward.

Wire explicit property kinds, selection, IDs, failure messages and verdicts through
`checks`, walker, driver and BenchExec. The property reader currently accepts
only one CHECK; valid-memsafety normally has three. Keep assertion checks separate
from memory properties while ending paths after earlier invalid operations.
The importer currently drops `--no-bounds-check`; it must preserve that option
once bounds checks exist. There are 158 imported C fixtures whose Needs headers
mention `--memory-leak-check`, but this is a candidate pool, not an enablement
estimate: many also need other flags or detailed trace formats.

Native diagnostics can ship before competition witnesses. Current YAML witnesses
only target reach_error. Memory access/free targets need extension, and the 2026
rules require GraphML for memtrack and memcleanup violations, so complete SV-COMP
support is a further deliverable. Revalidate the applicable rules when integrating.

For each step, require passing and failing plain-C tests, 32/64-bit boundary and
branch-merge tests, incremental/non-incremental agreement, no false success after
an unwind cutoff, and unchanged default ReachSafety regressions. Measure a fixed
allocation-heavy and array-heavy set with checks enabled and disabled; unchanged
programs should not pay for lifetime/reachability machinery when it is unused.

## Proposed defaults and current overflow coverage

The proposed default profile enables assertion and pointer checks. Pointer checks
should be documented as null/out-of-bounds/stale accesses, invalid frees and writes
into read-only objects, so users do not have to discover a separate bounds switch
to get ordinary memory protection. Provide `--no-assertions` and retain
`--no-pointer-check` as opt-outs. The assertion opt-out does not exist yet, and
the pointer opt-out currently controls only writes into constant objects. These
are proposed semantics for the implementation, not present guarantees.

Leak checks, arithmetic overflow checks, races and deadlocks stay opt-in. Keep
unsigned overflow and shift checks separately selectable. Describe leak-policy
semantics explicitly: unfreed allocations at termination and allocations losing
reachability are distinct checks. Print enabled check families near startup so
`VERIFICATION SUCCESSFUL` has a visible scope. Unwinding assertions remain enabled
independently of the user-assertion switch, because disabling user assertions
must not turn an insufficient unwind bound into a complete proof.

A property file selects the checks required by that property, as the existing
no-overflow property does. Reject explicit disable flags that conflict with the
requested property instead of silently weakening it. Rust's existing overflow
panics are program behavior and need not be suppressed by the C default profile.

C overflow checking already forwards `--overflow-check` to clang's signed
integer-overflow sanitizer, `--unsigned-overflow-check` to unsigned overflow,
and `--ub-shift-check` to shift instrumentation. Trap-mode `llvm.ubsantrap` calls
become violations during the walk. Signed instrumentation covers arithmetic
including negation and signed division overflow; division by zero and lossy
conversions are separate checks and are not automatically included. The
no-overflow property file enables signed instrumentation and selects its failures.
Raw IR needs instrumentation supplied by its producer; frontend sanitizer flags
reject IR inputs. Rust compilation currently always enables rustc overflow checks.

Re-ran five existing regressions with the #256 Release build:
`property_overflow_true`, `property_overflow_false`,
`endless_loop_overflow_false`, `overflow_builtins`, and `rust_source_overflow`.
All five pass. This confirms the existing path, not exhaustive overflow coverage.
