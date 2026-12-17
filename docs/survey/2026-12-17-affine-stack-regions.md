# Affine equalities over stack cells and indexed writes

The ordinary hull now treats static stack cells like global cells. A
descriptor identifies a base, byte offset and width within one object.
The walker rebuilds the address from the current frame at each arrival,
so a GEP in the body need never have executed. Only globals can start
from module initializers. Stack cells start independent and predecessor
stores supply values. Partial and unresolved writes still forget the
affected coordinates.

A second hull tries the constant suggested by indexed stores in a
dominating loop over the same object. It folds integer users of the
load, including casts and comparisons, and follows the resulting
branches during candidate generation. When a scan index is narrower
than the accumulator, this hull lifts constant starts and additive
steps into the accumulator width and proposes a zero-extended index in
the equation. The ordinary hull still runs independently.

Neither coverage of the reads nor absence of wrap is assumed in the
proof. Entry and preservation check the equations against the actual
memory and integer operations. In particular, an overwrite at index
five defeats the uniform relation in the new negative control.

## Local comparison

I compared the existing binary at 2b7401fe with the change on f75b33525,
using incremental BMC, k-induction, unreach-call and a maximum bound of
nine on ILP32 and LP64. The two revisions differ in other walker changes,
so these are verdict observations across builds.

| Cases | Runs | Earlier binary | With this change |
| --- | ---: | --- | --- |
| Draft, nondeterministic bound, start at one, nonzero stack offset | 8 | UNKNOWN through nine | Proved at one |
| Corresponding unsafe controls | 8 | Counterexample at eight | Counterexample at eight |

The selected affine and memory induction regressions had 78 passes and
four FUTURE skips, covering the later write and outer loop on both
targets. The uniform equation cannot account for the change in slope
when the scan crosses an overwritten element. That part of #1849
remains open for guarded equalities.

Follow-up issues: #1851.
