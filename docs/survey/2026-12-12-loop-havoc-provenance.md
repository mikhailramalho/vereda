# Scalar writes to pointer-bearing loop objects (#377)

The induction header must represent every reachable visit, including the
first one. In the regression a heap record passed to a helper and a global
record each hold a counter and a pointer. On both targets the supplied
main binary (d7e67cdc8) refuses the step because the destination contains
pointer provenance. At bound four the safe program stays UNKNOWN. The
base finds the twin's fourth increment and reports FAILED.

## What can change

A pointer load obtains its object ID from the first byte and its address
bits from the whole value. The first byte can be at any offset. Integer
provenance asks the loader to convert an address again, which can lose a
private target. A stored null has object ID zero. A scalar store to another
byte can change the address bits without changing that ID. Unwritten stack
and heap bytes may also carry the garbage tag used for invalid accesses.

Data havoc flushes cached writes, takes the current provenance array and
gives the object an independent fresh data array. The exact operation
preserves the tags at every index. Field partitions undergo the same
operation, with the original index width and element size. An element
array already has a single integer tag. Other objects, allocation metadata,
lifetime and initialization are unchanged.

For a loop of scalar stores, keeping every tag unconditionally would be
unsound too. At each byte either no earlier iteration wrote it, or the last
such store gave it integer provenance. The header models this disjunction
with a fresh array of bits per object. Selecting the actual set of written
bytes and the actual data reconstructs any concrete history, including
partial and conditional overwrites. Independent choices admit extra
histories. They can refute induction, but only the reachable base supplies
a counterexample. The lambda records its source array for later candidate
and call traversals. An arbitrary external-call header must also allow ID
zero, which the stored-pointer reachability graph omits.

## Admission

Direct mixed storage goes through the same effect and capture audit as
invariant argument and heap destinations. The planner validates the roots
and snapshots initialization before any changes. It recognizes concrete
pointer IDs under choices alongside garbage and integer tags. Unknown
provenance, unplaced or varying destinations and possibly null bases still
fail closed. A loaded slot or a recurrence link used to justify the plan
must remain stable. Pointer stores and transfers can move IDs to new
positions and need a different proof. The scalar rule does not admit them.
The existing initialization rule still covers untouched bytes and excludes
copies that could reset initialization. Prefix narrowing stays restricted
to the original direct integer path.

A possible edge suffices for alias discovery. Counting it as evidence of
continued heap reachability could hide a leak after an overwrite. When
tracking reachable memory with heap objects present, a pointer-bearing
destination therefore still stops this step. Cleanup based on lifetime
alone does not require that graph.

## Verification

On both 32-bit and 64-bit targets the safe twin now proves at k = 1 and
the failing twin still reaches the error at the fourth increment. Clang
ASan and UBSan builds exited 0 and 1 respectively without diagnostics.
The sandbox required user-mode i386 emulation for the 32-bit executables.
The solver tests cover different tags within one pointer, a copied source
that was later cleared, projected fields, private targets, null and garbage.

A comparison of 60 induction tasks (131 RUN configurations) against the
supplied main binary kept all correct answers. The worktree produced 33
SUCCESSFUL, 70 FAILED and 28 UNKNOWN. Besides the two new proofs, seven
fixed-allocation checks gained proofs and four leak checks changed from
incorrect success to failure. Those differences agree with the existing
[memory-induction change](2026-12-12-memory-induction.md) already in the
worktree and absent from the supplied binary.

The counted-loop termination path uses the same header construction.
Four variants capture an array address after a bounded loop. Each writes
only scalar values at indices modulo four, and the nested search always
finds the zero in a separate fixed input. The former UNKNOWN expectation
now requires TRUE for all four ways of capturing the address.

Follow-up issues: Model new pointer IDs from pointer stores and transfers, and derive exact heap reachability through conditionally overwritten bytes.
