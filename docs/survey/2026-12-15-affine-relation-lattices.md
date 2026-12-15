# Integer relation lattices for affine header hulls

Review of #1839 identified an incompleteness in equality extraction. A
primitive rational nullspace basis need not generate its integer relation
module. For the trajectory c += 3, b += 2, a += 1 from zero, the equations
2c = 3b and b = 2a leave a parity ambiguity after reduction modulo a power
of two. They cannot establish c = a + b.

The shared integer row utility now computes the complete integer kernel.
Starting from the identity lattice, it restricts that lattice by each
homogeneous equation. Euclidean column operations are unimodular and
preserve every integer combination. They turn the equation's coefficients
into one gcd followed by zeros; deleting the corresponding basis vector
therefore gives exactly its integer solutions. Repeating this restriction
produces a lattice basis, including with several constraints or coefficients
larger than a machine integer. No division occurs in the residue ring.
Affine hulls use the shared complete integer kernel. The capped path-equality
producer keeps its primitive rational generators and ordering locally in
`path_equalities.cpp`. Its coefficient filter can reject an arbitrary lattice
basis even when the module contains useful small rows.
Preserving that selection avoids losing its established 200-counter proposals.

The reachable-state hull remains a rational homogeneous span. Transfers
change only assigned coordinates in its existing generators, evaluating
sparse expressions against each old row before simultaneous phi writes.
Unsupported results add independent directions. Projection zeros body
coordinates in place. Generators need reduction only at a CFG join, where
ordinary exact span insertion removes dependencies. This preserves the
same hull and dimension-based termination argument without eliminating the
entire span after every instruction. There are no new coefficient, dimension,
iteration or elapsed-time limits.

Under unreach-call, proposal dimensions follow data dependencies from
control predicates in functions that can reach the property, together with
writes that can communicate with a later check. Argument dependencies follow
actual call sites, and result dependencies follow callee returns. The
selection deliberately includes every predicate in each relevant function
and every reachable write; it can retain unnecessary dimensions. Removing a
dimension merely omits proposals and never assumes a property. Other safety
properties retain all dimensions. The driver applies unsettled-header selection
to affine equalities, but keeps them independently of the step-model family
screen.
An older queued equality can already exclude that one sample without
providing a sufficient or inductive basis for the property. Removing the
affine family in that case lost the c = a + b proof for unsigned long.
The octagon screen keeps independently checked supporting ranges and
congruences. A queued equality or a congruence with a different modulus may
fail preservation, so neither suppresses a strictly implied new congruence.
For x += 200 and y += 100 in bytes, the domain correctly infers y mod 4 = 0.
Previously, the queued y mod 100 = 0 hid that fact and then failed at wrap.
Keeping the divisor supplies the missing hypothesis alongside the affine
25*x + 14*y = 0. Since 25 is odd and y is a multiple of four, these imply
x = 2*y modulo 256. The rational hull and octagon arithmetic were already
sound; the loss occurred between production and independent proof checks.
Entry and preservation checks remain the authority for every proposal.
Callee discovery uses the shared IR helper, including mismatched call types.

The i8 and i32 regression pairs cover the saturated relation basis. Additional
unsigned-long and byte-wrap pairs cover independent affine selection and
supporting congruences. Safe programs are proved, and the false twins retain
their counterexamples.

The unit suite replaces the exhaustive C-arithmetic residue loop with
analysis checks for symbolic outer parameters, nested-loop equations,
transitive callee following with mismatched call types, property dependency
selection, and saturated i8/i32 relation bases. The last check requires a
unit determinant in the independent relation coordinates, detecting the
index-two sublattice that caused the review example.

Incremental transfers preserve all 198 relation rows in the 200-variable
example with independent immutable inputs. Property dependency selection
retains the pertinent equality. Those unrelated dimensions remain live through
a return value; omitting them is appropriate for unreach-call.

Remaining domain scope is unchanged: arbitrary modular congruences,
cross-width casts, and memory-backed dimensions are not inferred by this
integer-lift mechanism. Nested scalar CFG loops are analyzed; parameterized
memory summaries remain a separate extension.

Follow-up issues: #1849, #1850, #1851, #1852, #1900.
