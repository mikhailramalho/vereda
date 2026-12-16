# Preserving a pointer through a byte self-copy (#1720)

On `cca6b3aed` both widths reported FALSE_MEMTRACK for the reachable
second allocation. Preserving the pointer representation during the walk
alone still left induction inconclusive because the header write set
forgot the pointer. With the same recognition in both places the original
program proves at bound one on ILP32 and LP64 with incremental BMC,
k-induction, valid-memsafety and a maximum bound of 32.

The load and store must be simple and in the same block with no
intervening write. Clang can emit separate GEPs and integer extensions
for the two uses of the same index. Check the common SSA inputs and
extension operations. Preserve the access checks and events, and omit
the redundant byte write from the sequential walk and loop summary.
Ordinary stores, including restoring a byte after a write, still execute.

The fixed-count and symbolic-count twins that clear the link give
FALSE_MEMTRACK on both widths. The whole-pointer memcpy control keeps
the object reachable. The out-of-bounds self-copy still gives FALSE_DEREF.
The focused rerun had 334 passes, two skips and zero failures.

Follow-up issues: none
