# Fixed global cells in the affine hull (#1908)

A loop can preserve an equality that the program only tests after the
loop. In the new struct example LLVM moves one field into a header phi
and leaves the other in memory. On main at `cca6b3aed`, the hull has two
coordinates and finds no equality. Tracking the cell alongside the phi
gives the modular equality `storemerge - 3 * pair.x = 2`.

## Transfer

The hull groups simple, in-bounds integer loads by global, byte offset
and integer width. It finds descriptors in the loop and its exit blocks
for locations with a matching store. This also starts a hull for a width
with no header phis. The cell survives header projection, while each
load result is an ordinary temporary that captures the value when read.
The analysis can therefore distinguish two loads separated by a store.

On an entry block edge of the entry function, the module initializer
supplies the initial bytes. Other incoming edges start with independent
cells. Replay stores in the predecessor and transfer full-width stores
in program order. A partial store forgets overlapping cells and an
unresolved write forgets all possible targets. A straight-line helper
binds its formals at each call and maps constant offsets back to the
actual addresses. Branching writers remain conservative (#1949).

The descriptor and snapshot reads come from #1894 at `a4dd8f746`.
Only explicitly marked operands read the arrival memory. A dominating
SSA load keeps its ordinary meaning. The walker retains the #1798 write
set for havoc and checks initiation and preservation on the program.
Source witnesses omit claims without a source spelling for their cells.

## Local checks

With `--k-induction --max-k-step 3`, all six safe runs (struct fields,
constant array indices and escaped scalars on ILP32 and LP64) change
from UNKNOWN to a proof at bound one. Three controls with a byte write
or a variable index produce counterexamples. The producer unit finds
nine independent equalities over ten cells without any comparison,
eight after a partial write to the first cell, and none after an
unresolved store or opaque call. All twelve runs from the six #1894
C tests give their expected verdicts at a maximum bound of five.

## Why the finite templates stay

The ten minepumps from the December 12 global-cell survey use spec1
products 57 through 60 and spec2 products 49 through 52, 57 and 58.
I ran them locally on ILP32 with the unreach-call property, incremental
BMC, k-induction and a maximum bound of three. A separate build omitted
only the call to `globalCellCandidates`.

| Build | Proofs at bound one | UNKNOWN through bound three |
| --- | ---: | ---: |
| Main | 10 | 0 |
| Fixed cells | 10 | 0 |
| Fixed cells without finite templates | 0 | 10 |

The smaller `kinduction_pump_relation_safe.c` also loses its proof.
The pump needs a range relating water and pump state, which an affine
equality alone cannot express. This local loss rules out removing the
finite templates and their caps. The new hull has neither cap. No full
nightly comparison was run.

Follow-up issues: #1949 (branching writers), #1849 (written regions),
#1900 (affine return values).
