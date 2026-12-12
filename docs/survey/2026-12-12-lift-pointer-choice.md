# Lift pointer choices through offset arithmetic

Issue #1392, following #1365 and PR #1377. The earlier survey is
[Copies and fills through a choice of two constant pointers](2026-12-10-choice-pointer-copies.md).

## Design

`Terms::advancePointer(p, delta)` owns the object/offset decomposition, using
`delta.width()` as the offset width. `Memory::advance` delegates to it. When
both immediate arms of `p` are pairs (a constant encoding, or a concat with
that offset width), it constructs `ite(c, advance(x,d), advance(y,d))`.
Otherwise it retains the previous projection/addition/concat encoding.
It does not recurse into nested pointer choices. Each arm must have at most
32 distinct DAG nodes, including leaves, and the repeated delta at most 16.
These structural bounds admit small GEP expressions while bounding inspection
and the arithmetic rebuilt in both arms. Operand DAGs and guards remain
shared; large arithmetic and arbitrary choice trees are not distributed.
The bounds only select an equivalent encoding, never a verdict or an
approximation, and never depend on time or solver answers.

The matching extract fold projects a small immediate choice of 32-bit object
IDs and 32- or 64-bit offsets, under the same 32-node arm bound. Exposing
symbolic offsets matters: otherwise a preserved pointer choice can hide the
offset from range queries and prevent finite-domain known-byte loads. An
initial measurement showed that loss on the new symbolic-offset fixtures;
the projection fold addresses its cause rather than selecting encodings
according to benchmark outcomes. Arbitrary value choices are not projected.

The rewrite is pointwise bit-vector distributivity: each branch keeps its
object bits and adds the same delta modulo the original offset width. It
requires no independence between the guard and delta, no non-aliasing fact,
and no assumption that the offset cannot wrap.

Every constant arm and constant byte displacement fits these bounds.
Consequently `bytePtr`'s old constant-choice special case is redundant and
has been removed. Its zero-displacement shortcut remains.

The existing binary constant-arm `lift` now aligns opposite guards by swapping
the second operand's arms when the guards negate one another. It still
requires constant arms and a constant unsplit operand; unrelated guards are
not distributed. This matters because equivalent ites are hash-consed in the
orientation first built, so independently projected object IDs and offsets
can have opposite orientations.

Unsigned division and remainder now use the same constant-arm lift. These
were also necessary for the non-power-of-two field mapping: even after
aligning opposite guards, an unreduced division/remainder would hide the
constant alternatives. With all these folds, the field index, remainder and
byte displacement retain their correlation even when the remainders differ.
No change to `computeFieldLayout` is needed. The direct term regression builds
a stride-12 offset choice between 4 and 17, primes the residue on the opposite
guard, and checks that field projection gives a constant pointer choice at
offsets 0 and 5. This pins the independence from a common-remainder proof.

## Validation and measurements

The new C regressions are `mem_advance_choice_safe`, its FAILED twin
`mem_advance_choice_false`, and `mem_advance_choice_fields`, each at `-m32`
and `-m64`. They cover constant and symbolic displacements after a pointer
choice, and a field read from a 12-byte-stride array. A term-level unit test
also checks symbolic pair arms, opposite guard orientations, and the
fallbacks for large deltas, large arms, non-pair arms and nested choices at
both pointer widths. Run natively under ASan and UBSan over all four
combinations of their two nondeterministic inputs, the three programs agree
with Vereda's verdicts at 64 and 32 bits with no sanitizer finding.

On the pointer-choice and list regressions (every `mem_*choice*` and
`choice_*` test, and the imported linked-list and invariant-list tests),
all 71 completed verdicts agree before and after; `is_pointer_invariant_list`
times out with both binaries. Counting the distinct terms handed to the
solver, 11 runs get smaller (the symbolic-length copy and fill tests,
`choice_fields_safe` at 64 bits from 32 terms to 1, `choice_fields_false`
from 18 to 3, the new 64-bit field test from 50 to 39), 5 get slightly
larger (the per-arm offset arithmetic of the four advanced-pointer tests,
seven terms each, and the 32-bit field test, one term), and 55 are unchanged.
Preserving a choice is not always the smallest encoding, but here the
difference is small either way. A first version without the extract
projection grew the 64-bit field test from 50 to 171 terms, because the
preserved choice hid the offset from range queries; the projection fold
removed that.

On the benchmark box, 396 memory-safety tasks likely to combine pointer
choices with offsets (192 uthash, 60 array-memsafety, 40 memsafety, 34
memsafety-ext*, 32 list*-properties, 25 forester-heap, 7 heap-manipulation) gave the same 217 correct
answers before and after, under `--incremental-bmc` at 60 s, with no task
changing time or memory beyond noise. The one difference, memsafety/test-0237,
ran out of memory at 57 s before and times out now at the same peak. The
change is neutral on these sets; it removes `bytePtr`'s special case and makes
the field-mapping cases above exact without a common-remainder proof.

Follow-up issues: none.
