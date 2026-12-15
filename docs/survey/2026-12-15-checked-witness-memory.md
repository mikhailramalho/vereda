# Checked witness reads from induction memory

Issue #1816 follows the witness-input work in #1159 and the closed draft #1786.
The importer accepted a closed integer expression, including direct scalar-global
loads, but rejected a load whose address was another load, a pointer phi, or an
indexed address. Main rejects `(*p & 7u) == 0` as an
unsupported memory read and cannot prove the safe regression within bound four.

## Mechanism and proof obligations

A witness remains a proposal. Import a dependency-ordered scalar expression from
the separate marked module, resolving source bindings to the original header.
Allow pointer leaves, simple integer and pointer loads, pointer comparisons,
selects, and indexed addresses. Resolve global addresses separately from global
contents. A source pointer bound to a stack allocation denotes its address;
scalar candidates instead use allocations to denote their contents. Constant
indexed addresses use the same binding map as instruction addresses. A load of an array's first element may spell its address as the array
global itself; that must go through memory, rather than the scalar-global fast
path. Calls, volatile or atomic reads, stores, and unsupported casts remain
unavailable as witness expressions.

Evaluate imported loads in a private copy of the current arrival's memory. Use
that arrival's phi arguments, facts, and path context. Restore every private
encoder binding afterwards, and prevent detached instructions from becoming
independent transition inputs. Reads neither execute in the verified program nor
create program checks or path assumptions.

The candidate means the conjunction of its expression and every imported read's
validity. For each read, require positive evidence that its provenance names a
tracked existing data object, that its complete byte range fits, that its lifetime
has not ended in this snapshot, and that its alignment is sufficient. Include
initialization when initialization tracking is enabled. Unknown, unchecked,
integer-derived, null, and code addresses provide no such evidence. An unsupported
memory representation makes the detached candidate unusable rather than making
the original program unsupported.

The existing negative bounds-check helper deliberately exempts several unknown
memory cases. Negating it would therefore be insufficient evidence for a witness
read. The new positive predicate enumerates tracked object identities and checks
existence and unsigned byte bounds directly. Lifetime comes from the snapshot
taken at the claim, so a later free or lifetime end cannot contaminate an earlier arrival.

The existing candidate machinery checks this complete conjunction at base visits
and after the arbitrary-header transition. It assumes it only through the usual
checked candidate hypotheses and eliminates refuted candidates. No program check
is disabled. If a pointer switches between two cells, a property of only its
current pointee is generally not inductive; both cells need supporting claims.
The regressions cover this refusal as well as the joint proof.

## Validation

The new safe C regression changes from UNKNOWN to SUCCESSFUL at both data widths,
with an inductive proof at bound one. Its failed twin remains FAILED. Both use the
unreach-call property and a defined `reach_error` body. The witness-input tests
also cover indexed reads, direct array addresses, false entry and preservation
claims, out-of-bounds reads, pointer-phi arrivals, and source pointers to stack allocations. A solver-backed memory test
checks bounds, symbolic offsets, null and integer-derived pointers, conditional
existence, freed and expired objects, and distinct lifetime snapshots at both
pointer widths.

Two existing scalar-global witness fixtures pointed to an initializer or an
assertion rather than their loop. Their locations are corrected so the input is
actually exercised; the safe fixture can then leave FUTURE mode.

The fixed sample contains 60 relevant configurations compared against
main: no previous answer was lost or changed, and two UNKNOWN results
became SUCCESSFUL. This is verdict validation, not a performance evaluation.

All programs run natively under ASan+UBSan at 64 bits: the safe ones exit
normally and the failed ones reach their explicit error without sanitizer
findings. Under unreach-call alone the dead-object check is not applied to
witness reads; claims over a dangling stack pointer are then still refuted by
the base and step checks rather than dropped. `ctest -L vereda` passes.

Follow-up issues: #1868, #1869.
