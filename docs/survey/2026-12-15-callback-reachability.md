# Callback reachability after arbitrary-header induction (#1753)

## The historical refusal is no longer the safety boundary

The issue refers to the 2026-12-12 callback-results survey and its first
refusals after #1741. This checkout includes #1782, described in
[the arbitrary-header survey](2026-12-13-arbitrary-loop-headers.md).
`Walk::anyIteration` dispatches safety induction to `inductionState`
before reaching `analysis::loopWrites`. Consequently the foreign callee
pointer, integer-derived pointer, pointer-bearing storage and unplaced
root refusals in the old transition builder no longer gate safety steps.
That builder still serves termination and cannot be changed as a fix for
this safety issue. No production code is changed here.

`headerWrites` maps ordinary write destinations through all scanned call
sites. Unresolved destinations widen to all mutable objects instead of
rejecting the step. `havocHeader` gives independent data and provenance
to bytes and accounts for initialization and allocation history. This is
an overapproximation; admitting a pointer does not require assuming a
fixed pointee or dropping its dereference checks. The existing loaded-slot
precision path requires both provenance validation and disjointness from
the complete destination union.

## Stable reachability means a closed upper bound

A callback need not preserve the exact graph or even the exact reachable
object set. It can overwrite a link with null, its own argument, or a
previously reachable object. The native fixture here overwrites a value
through a link and then redirects the link into the containing object.
The formerly linked object is no longer reachable through that argument,
but its earlier write persists. An equality-of-reachable-sets invariant
would be false for this ordinary callback behavior.

The useful invariant is a finite alphabet C of possible object identities.
Start with all callback argument roots, outside storage, declared external
globals, and every ordinary destination capable of retaining an earlier
callback write. Include containing objects for split fields and close all
pointer edges before havoc. If ordinary writes cannot add provenance,
there are no lifetime changes or unrepresented allocation generations,
and every opaque-call write can only redistribute identities from C,
then every subsequent graph has its edges within C. The graph itself may
change. Root provenance, offsets, initialization and lifetime remain
separate obligations. Integer decoding must never be justified by a
pointer type alone. A finite identity alphabet does not establish an
in-range offset or a live object.

The memory layer already implements the core closure and independent
per-byte alphabet havoc in `loopCallObjects` and `havocLoopCall`. Existing
`memory_havoc_provenance` tests cover closure after repeated calls,
independent slot choices, private targets below lambda/store/choice nodes,
and retained garbage provenance at both pointer widths.

## Remaining precision and a design

The safety header currently attempts this closure only when there are no
unknown destinations, added edges, allocation sites or historical objects.
Its argument collector records underlying actual values, but the walker
can place only globals, functions and dominating header-frame static
allocas. A callee formal or foreign load can therefore prevent closure
precision even though the call itself is admitted. Moreover generic
external calls set `implicitWrites`, so their ordinary header havoc remains
opaque; narrowing their provenance alphabet alone does not establish a
precise byte footprint. These are precision gaps, not the old refusals.

A follow-up should add a header-frame root description shared by external
arguments and write destinations. Resolve each formal through every exact
scanned call site; keep every phi/select alternative. A dominating saved
load must use its saved SSA binding, never a fresh read of its source.
An iteration-local foreign load instead needs a recursively resolved slot
description. Read candidate slots on a copy of the entry state and certify
their complete provenance before mutation. Track source slots separately
from the objects the loaded values name.

Build the entire argument/destination/external union before choosing a
havoc plan. Unaffected source slots can use the existing complete-pointer
stability check. For slots intentionally inside C, changing their links
can be admitted only if the post-state domain permits every identity and
offset allowed by the existing call model; requiring the original pointer
value would unnecessarily reject a valid redistribution. The proof must
also cover a conditional callback that ran before the arbitrary header
but is skipped by the replayed iteration. Whole-object closure must include
field owners, constant containers' outgoing edges and retained outside
pointers. Unknown provenance, new edges or lifetime effects must keep the
current broad fallback. No partial root set may narrow havoc.

The smallest useful implementation would resolve acyclic foreign slot
chains with constant offsets and no allocation/lifetime effects, establish
the union once, and retain broad byte havoc until the external write
footprint is separately certified. Add adversarial twins for a second call
site with a different actual, a saved load whose slot changes, a callback
that replaces a link, and a conditionally retained write. A later extension
can use a checked finite object-membership invariant for mutable source
slots. Persistent allocation generations remain a separate mechanism.

Callee-local storage also needs its lifetime proof. Mapping a callback
argument to an alloca cannot justify retaining that activation's object at
a later header: the callback might retain an address after the frame has
returned. Keep the existing private-local and stack-generation gates.
Extending admission here requires separating ephemeral private locals from
escaping objects and representing expiration across calls, rather than
assuming that a fixed allocation instruction denotes one persistent live
object.

## Regression and sample validation

The two new C fixtures run with the unreach-call property, k-induction and
maximum bound three at both widths. A helper loads the argument from a
nonzero-offset field of a global holder: the prepared IR retains offsets
four and eight respectively, followed by an unknown-target call. Its
pointee contains another pointer. The safe fixture masks the callback's
scalar return through a helper and checks the stored result. The false
twin observes a retained pointee write at iteration two, after the callback
has been skipped. Both binaries prove the safe fixture at bound one and
return FAILED on the false twin, without an unavailable-step message.
These tests establish existing admission, not a new proof from this change.

| Fixture | Supplied main, ILP32 / LP64 | Worktree, ILP32 / LP64 |
| --- | --- | --- |
| callback_reachability_safe | SUCCESSFUL / SUCCESSFUL | SUCCESSFUL / SUCCESSFUL |
| callback_reachability_false | FAILED / FAILED | FAILED / FAILED |

Clang 21 compiled each fixture with ASan and UBSan, using a real native
callback and a finite 32-iteration schedule. Native LP64 exits are zero and
one, with no diagnostics. Direct native ILP32 execution receives SIGSYS
in this environment for both sanitizer binaries. The same binaries run
under i386 emulation with exits zero and one and no diagnostics. Native
ILP32 agreement is therefore unverified, not inferred from emulation.

Use the same reconstructed sample as the cited survey: the first 34 rows
of the available list plus all 23 HID rows, 57 distinct tasks. Use each
preprocessed input with unreach-call, LP64, incremental BMC, k-induction
and maximum bound three. All verifier processes have an eight-GiB address
space limit; run at most two concurrently. The supplied main executable
reports commit fea558c8; this worktree is based on 7f8bbd88a. No production
sources differ from that worktree base. A deadline is a resource limit,
not a semantic verdict, and no performance conclusion is drawn.

| Main | Worktree | Tasks in initial comparison |
| --- | --- | ---: |
| SUCCESSFUL | SUCCESSFUL | 19 |
| UNKNOWN | UNKNOWN | 5 |
| UNKNOWN | Deadline | 2 |
| Deadline | SUCCESSFUL | 1 |
| Deadline | Deadline | 30 |

The initial process limit is 20 seconds including compilation, as in the
previous survey. All 19 definitive main answers are preserved; no FAILED
answer appears in the sample. No run on either binary reports the old
foreign-callee-pointer, integer-derived-pointer or unplaced-root refusal.
The initial logs identify callee-local allocation refusals in 12 main
runs and 13 worktree runs, recursion in one run per binary, and historical
allocation inconclusiveness in five runs per binary. These are observations
of the executed prefixes, not a complete static inventory: a deadline can
precede the first refusal. No new driver proof is attributed to this change.

Individual reruns with a 60-second process limit return UNKNOWN for
acpi--fan and block--paride--aten on the worktree and SUCCESSFUL for
hid--hid-lcpower on main. After these reruns, the paired semantic outcomes
are 20 SUCCESSFUL/SUCCESSFUL, seven UNKNOWN/UNKNOWN and 30 cases with no
verdict on either binary. There is no observed wrong or lost definitive
answer. The ILP32 and LP64 library-model bitcode hashes match between the
two binaries.

The focused closure, callee-write and global-pointer-slot unit checks
report 100% tests passed, zero tests failed out of three. The requested odd and even labeled halves each reached the 295-second
process deadline. Completed results numbered 2,636 and 3,251 respectively.
Continuations covered the remaining cases. Across both halves there are
6,504 distinct labeled configurations: 6,279 passed and 225 skipped, with
no unresolved failure after native-sanitizer retries. The two initial
failures were ASan shadow-memory reservations in source_invariants and
guarded_witness under the inherited address-space cap. Both pass with
native sanitizer children exempt and verifier launches still capped and
timed out. The existing FUTURE summary_count_accumulator test times out
at both widths and is skipped by the harness. Other skipped configurations
also remain unverified. The final focused run of the new fixtures reports
100% tests passed, zero tests failed out of four.

Follow-up issues: header-frame resolution of callback arguments and acyclic foreign slot chains; certified external byte footprints; checked mutable-slot identity alphabets; escaping callee-local storage lifetimes; persistent allocation generations and observable address reuse.
