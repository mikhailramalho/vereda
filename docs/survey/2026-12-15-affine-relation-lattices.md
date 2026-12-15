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
Both affine hulls and path equalities use this utility. Affine hulls use the
complete integer kernel; the capped path-equality producer keeps its earlier
primitive rational generators and ordering. Its coefficient filter can reject
an arbitrary lattice basis even when the module contains useful small rows.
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
properties retain all dimensions. The driver also applies the existing
unsettled-header and step-model family filters to affine equalities. Entry
and preservation checks remain the authority for every retained proposal.
Callee discovery uses the shared IR helper, including mismatched call types.

The regression pair at each of i8 and i32 uses a nondeterministic loop so
that a counted-loop summary cannot bypass equality extraction. At both
ILP32 and LP64, the original PR binary and main return UNKNOWN for the safe
programs and FAILED for their twins. The revised binary proves all four safe
configurations and retains all four FAILED answers. Native Clang sanitizer
checks cover all iteration counts from zero through 255 for each program,
including byte wrap, with 1,024 matching executions and no address or
undefined-behavior diagnostics.

The unit suite replaces the exhaustive C-arithmetic residue loop with
analysis checks for symbolic outer parameters, nested-loop equations,
transitive callee following with mismatched call types, property dependency
selection, and saturated i8/i32 relation bases. The last check requires a
unit determinant in the independent relation coordinates, detecting the
index-two sublattice that caused the review example.

A focused run covering the domain and difference-bucket units, all affine
controls, and retained step resumption completed 40 configurations with zero failures; ten existing
FUTURE configurations were skipped as expected. On one 200-variable LLVM
probe with independent immutable inputs, direct affine analysis took 57.08 s
before the change and 0.91 s with incremental transfers while retaining all
198 relation rows. Property dependency selection retained the one pertinent
equality and took 0.0034 s. These are single-run guides, not general benchmark
claims. The probe includes unrelated dimensions that remain live through a
return value; omitting them is appropriate for unreach-call.

After preserving the legacy path proposal ordering, both broad regression
halves were repeated with the prescribed 295-second cutoff. They completed
1,620 and 1,739 configurations, respectively, with zero failures. Across both
halves, 3,294 configurations passed and 65 were skipped as expected. Another
3,177 configurations did not finish within the cutoffs; the entire suite is
not claimed passing. The unchanged 200-counter path test passes in both the
focused validation and the final broad run.

Remaining domain scope is unchanged: arbitrary modular congruences,
cross-width casts, and memory-backed dimensions are not inferred by this
integer-lift mechanism. Nested scalar CFG loops are analyzed; parameterized
memory summaries remain a separate extension.

Follow-up issues: #1849, #1850, #1852.
