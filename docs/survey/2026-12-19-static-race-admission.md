# Widening static race admission

The race proof records the uninitialised-local marker as a whole-object write.
It uses the same lifetime, publication ordering, and conflict checks as other
writes. It does not assume that every marker is thread private. The points-to
analysis continues to invalidate unknown pointer contents written by opaque
calls, so admitting the marker cannot manufacture pointer provenance.

Lock identities include the storage object and byte offset. A new points-to
singleton query requires complete pointer facts, a known offset, no truncated
facts, and exactly one non-null target. Object-only completeness is insufficient:
two elements of one mutex array must never become one lock. Lock resolution
walks array and structure layouts, checks bounds, and requires default mutable
global synchronization storage, with a zero initializer for the enclosing
global. Ordinary data accesses must not overlap lock
bytes; exact pointer facts also improve their byte ranges. Unknown ranges
continue to refuse overlapping synchronization storage.

Both mutex initialization entry points require default attributes and initial
thread execution before every spawn. The internal model additionally carries
constant ABI size and alignment, which must match the resolved storage.
A direct initialization helper uses its outer call site for this ordering
check. Initialization contributes no held lock. Reinitialization concurrent with a
worker is refused.

Trylock is admitted when its result is compared with zero and directly controls
two distinct successors. No intervening memory or side effects are accepted.
Only the zero-result edge adds the lock. Existing exact agreement at CFG joins
and balanced helper returns remains mandatory. Unrecognized result uses refuse.

Regression pairs cover local arrays, initialization, conditional acquisition,
distinct array elements, and structures containing lock and data fields.
Each positive requires the static proof; each racing counterpart forbids it
and requires a race verdict for supported synchronization layouts. The array
and structure counterexamples require UNKNOWN because execution currently
refuses those layouts. Pointer-analysis assertions separately check exact
elements, symbolic offsets, nullable allocation targets, and opaque loads.

Native AddressSanitizer and UBSan executions check executable validity, not
race freedom: these sanitizers do not detect data races. Leak detection is
disabled because the execution sandbox prevents its thread inspection.

The complete race regression set passes all 78 checks, including both data
models for the new C tests and the pointer-analysis unit checks. Broad odd/even
regression shards reach their requested external deadline before completion.
Native sanitizer runs for all eleven new C tests pass.

The requested 60-row sample has 0 TRUE results before and 19
after, with 19 newly TRUE tasks and no verdict contradicting its YAML
property. Each run uses k-induction and its YAML data model and property, with
a full 120-second allowance and at most three concurrent verifier processes.
Per-task measurements are recorded in the review report.

Follow-up issues: none
