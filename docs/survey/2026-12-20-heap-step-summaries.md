# Historical heap identity in the inductive step

The ESBMC changes `333d07cc8a` and `e20b66b9d1` motivate havocking the
storage reached through loop-written pointers without pinning them to their
entry targets. Its points-to analysis also distinguishes an unknown target
from an empty set. This change reuses Vereda's existing arbitrary header
pointer domain; it adds neither entry-target restrictions nor empty-set
assumptions. No ESBMC code is copied.

The existing header havoc reserves one historical tag per allocation site.
These tags denote sets of generations, rather than individual objects.
Sequential reachability scalar loads through a historical tag return fresh
arbitrary integers or pointers. Pointer results range over historical tags,
objects present before the loop, and concrete allocations made in the step.
Volatile and atomic scalar loads and stores now use that same value domain
in the sequential walk; no cross-thread ordering is inferred. Ordinary stores
cannot constrain a subsequent historical load. This is a
weak update with the full value domain as its result: it includes every
previous value and every value written, at the cost of precision.

Bulk copies were another uncovered observation: copying a driver structure
from an old object reached a memory intrinsic before its fields became scalar
loads. Before a historical source is copied, the memory layer now refreshes
only the historical rows using the existing header havoc. Fresh data arrays
and header provenance include every concrete object and historical tag,
including private objects. Ordinary copy encoding then transfers those bytes
and tags to the destination. Each invocation can choose the source contents
of its concrete generation independently. A later copy refreshes the rows
again, so a previous write cannot overwrite another generation's abstract
contents. Memset and bulk writes are covered by the same rule: later scalar
loads forget contents, and later bulk reads refresh them. Concrete sources
and destinations retain their usual memory encoding.

A historical free is covered for sequential reachability as well. It has no
observable byte effect and must not release every generation sharing a tag.
Its historical arm is replaced by free(null); concrete arms still release
their exact object. Historical identities reserve no address space and their
addresses and lifetimes are already arbitrary, so new allocations still admit
reuse of an old generation's address. Size, lifetime, cleanup and other
properties retain their refusal; this rule supplies no lifetime proof.

Pointer equality was an uncovered observation even with that abstraction.
Two objects with the same site tag and offset need not be identical. The
step now gives each non-null equality or inequality observation involving
history a fresh Boolean. Concrete-only comparisons retain the ordinary
encoding; comparisons against literal null retain the existing encoding.
Ordered comparisons retain the address abstraction.

For every concrete execution, choose each new Boolean to match that
execution's comparison. The abstraction imposes no relationship between
successive observations, so it also includes inconsistent comparisons.
Those extra executions can prevent an inductive proof but cannot establish
one by excluding a real execution. Stores and loads preserve their existing
coverage rules. The abstraction applies only to sequential unreach-call
induction. Other properties retain the historical-observation refusal.

The comparison safe regression branches on a comparison through an old link and reads
a bounded integer through either arm. Main returns UNKNOWN at bound one;
the change proves it by induction. Two delayed-error regressions keep
multiple live objects from one site, write through an old alias, and exercise
an additional allocation/free site respectively. Both return FAILED before
and after. Native ASan/UBSan runs execute six iterations: the safe program
exits zero and both error programs reach the error hook (exit 42). Leak
detection is disabled because these reachability probes retain their lists.
The free-site test releases an allocation from the preceding iteration and
permits allocator reuse; it does not force a native allocator to reuse an
address. Additional safe copy, free and volatile-read regressions change from UNKNOWN to
TRUE at bound one on both pointer widths. The copy includes a pointer field
that is subsequently dereferenced. Its false counterpart writes through the
copied old link, then copies again from a different live generation. It
remains FALSE on both widths. Volatile byte counts preserve the bulk copy
through LLVM scalar replacement. All seven new C probes passed native ASan/UBSan
replay, with zero for safe probes and the error-hook exit for false probes.

Two existing FUTURE regressions now prove at bound one and are promoted:
`kinduction_heap_field_safe` and `kinduction_heap_list_safe`. The field and list
properties observe the preceding iteration's fresh allocation. Hypotheses
cover arbitrary older reads; the next iteration observes the concrete
predecessor initialized in the hypothesis iteration. List cleanup can now
release historical generations without a coverage refusal. Their false field
control remains FALSE, and native sanitizer replay agrees with all three.

Loop stack objects remain subject to the existing frame-private admission
check. A captured stack allocation needs frame expiration and identity
coverage before its earlier generations can use this heap abstraction.
Memory-safety properties likewise need per-generation size and lifetime
information. Arbitrary contents alone cannot justify those properties.

## Integration status

The requested integration of draft #2262 has not been completed. Its diff and
December 19 survey were reviewed, but the required merge failed because the
shared worktree Git metadata is mounted read-only. Current code and tests are
preserved; no code from that branch has yet been incorporated. In particular,
this work does not yet claim to supersede #2262.

The combined design must reuse its PointsTo write partitions and tracked
historical allocation sites. Bulk reads should refresh the matching historical
partitions for complete target sets and all historical rows for incomplete
sets. Its guarded concrete-only free and volatile support should replace the
overlapping local handling. No second points-to layer is needed. Combined
validation and the complete 80-task before/after comparison remain unverified.

Follow-up issues: none
