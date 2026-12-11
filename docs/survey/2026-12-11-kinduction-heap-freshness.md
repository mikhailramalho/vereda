# K-induction and allocation at an arbitrary header (issue 1440)

## Soundness argument, before implementation

A heap-allocating transition is sound in principle. Let H be an arbitrary
reachable header heap, including every retained object allocated before that
header. A successful allocation in the transition must extend H with an object
whose identity is outside the domain of H and outside the identities allocated
earlier in the step. Its bytes start uninitialised; its size and lifetime are
those of the allocation. Existing pointers and heap edges must retain their
meaning. Allocation failure must remain possible where the allocator model
permits it. Fresh object identity does not imply a fresh numeric address: a later malloc
may reuse the address of a freed allocation. Stored address integers and
dangling pointers must not accidentally exclude that behavior. The existing
allocator has a separate freed-address reuse path. Free changes liveness, not
identity. Each subsequent allocation must
use the updated freshness frontier. With those conditions, the usual induction
argument applies: the arbitrary state covers the actual header, and the step
simulates its next iterations, including allocation and retained old objects.

A fresh solver variable alone is insufficient: it can equal an old identity.
A distinct constant for each modeled iteration is also insufficient: it says
nothing about objects allocated before the arbitrary header. A symbolic fresh
identity with disequalities against the finitely enumerated objects still does
not represent the unbounded retained heap.

## Why the current step cannot implement that argument

`Memory::allocate` in `src/memory/memory.cpp` chooses its object identity from
`objects.size()`. This gives distinct identities for allocations explicitly
walked so far, including successive unrolled iterations. Object metadata,
layout, lifetime checks and heap provenance operate on that finite table.
`Walker::anyIteration` havocs the effects on known objects; it does not introduce
an arbitrary heap domain containing allocations from earlier loop iterations.
Its pointer-phi analysis follows object-preserving operations to pre-loop roots
and refuses a malloc result on a backedge as an unexplained pointer phi.
`Memory::loopScalarObjects` also refuses unknown object identities or unexplained
pointer provenance. Havocking bytes cannot create the missing metadata or heap
edges.

For example, a loop starting with `head = 0` and prepending one allocated node
per iteration can have any number of retained nodes at a later header. Taking
the entry heap, changing only scalar values and bytes, then allocating fresh
numbered nodes covers only a bounded prefix of those heaps. Dropping the audit
would not establish an inductive overapproximation. Restricting head to entry
roots would exclude actual later headers; allowing unconstrained identities
without metadata would not supply a sound heap simulation either.

The diagnostic named in the issue, "allocation in the loop or its calls", is
specifically the `AllocaInst` audit in `inductionCalls`, with an existing
exception for static noncapturing locals of callees. A bodyless malloc/calloc
instead reaches "external call in the loop". Removing either check is not a
heap abstraction. Free and realloc also affect persistent liveness, and pointer
phis currently refuse those effects.

A loop whose allocation is freed before every backedge may admit a narrower
proof, if no pointer, provenance or observable allocation effect persists. The
current callee-private stack exception does not establish those facts for heap
allocation. Extending it would require an escape/lifetime/effect proof, including
failure and address observations. It would not solve the retained-list case.

## Decision

Keep the allocation restrictions. General admission is mathematically sound
under the heap-extension semantics above, but not justified by the current
finite-object header abstraction. Supporting the requested retained-list case
requires a new mechanism: an arbitrary prior heap with metadata, provenance and
liveness, and a freshness frontier disjoint from that heap. Under the task's
stop rule, do not implement a partial relaxation or claim a new induction proof.

## Validation and measurements

The requested LLVM 23 build succeeded using cached dependencies. Both requested
ctest halves passed: 2082 tests each, zero failures (three and four skips). The
new false regression fails verification on iteration eight; the two safe tests
remain FUTURE, returning UNKNOWN at k=4. Native ASan/UBSan executions agree with
all three properties (twelve loop iterations supplied by a native nondet harness;
LeakSanitizer disabled because ptrace is denied).

The ten ReachSafety-Arrays tasks that allocate in a loop (through safe_malloc;
none calls malloc directly in the loop body) and two NoOverflows-Memory tasks
(list-ext-properties/test-0504_1, array-memsafety-realloc/array-realloc-2) stop
at the external-call refusal, so admitting allocation would be the first
obstacle there.

Follow-up issues: #1440 stays open for an arbitrary prior heap with a fresh allocation frontier. A narrower case, a loop whose allocations are all freed before the back edge, would need an escape and lifetime proof instead.
