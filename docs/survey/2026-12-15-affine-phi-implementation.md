# Karr affine hulls over integer header phis (#1812, step 1)

## Mechanism and arithmetic

`analysis/affine.cpp` now computes Karr affine hulls and supplies candidates
beside the octagons in the additional-candidate induction retry. It visits
loops in the entry function and reachable direct callees. Each integer width
has its own coordinate universe: header phis, immutable SSA inputs, and body
SSA temporaries. Memory is deliberately absent from that universe.

The domain is a homogeneous rational row space represented using primitive
arbitrary-precision integer rows. Empty is bottom; a point has homogeneous
coordinate one, and a direction has coordinate zero. Joining inserts the
incoming generators with fraction-free elimination, yielding the exact
rational affine hull. Assignments apply linear maps to those generators;
unsupported results add independent unit directions. This forgets only the
result, preserving equalities among unaffected coordinates. There are no
coefficient, path, iteration, or time limits in the domain.

The CFG worklist interprets add, subtract, multiplication by an integer
constant, and constant left shift. Right shifts, casts, loads, nonlinear
multiplication, and other unsupported results are forgotten. Selects join
both images. Every CFG predecessor is joined, without assuming branch
conditions. Edge phis are assigned simultaneously, including swaps. Header
back edges project away body temporaries. Nested CFG cycles also use joins;
this is not a parameterized nested-loop summary.

For n header phis, the initial header space already contains every free
immutable-input direction. Each strict subsequent header join increases its
dimension, and there are at most n further increases (n+1 including the
initial join). Block worklist scheduling can perform redundant joins, but
never widens or stops before a fixpoint. Dead temporary coordinates at the
header do not inflate this height.

Wrap is handled by **retaining only equalities exact modulo 2^w**, not by
Gaussian elimination in the residue ring. The rational hull describes
unbounded integer lifts of executions. The modeled affine operations commute
with reduction modulo 2^w. Each concrete bit-vector execution therefore has
a lifted execution, including arbitrary wrapped additions and shifts.
Unsupported results choose an independent integer lift. An integer vector
in the annihilator of this hull gives an equality on all lifted executions;
reducing its coefficients and constant modulo 2^w gives a sound bit-vector
equality. No even residue is divided. This intentionally misses relations
that require a modular module, such as parity of an increment-by-two counter.
Cross-width casts are forgotten instead of treating extension as a linear
map on residues. Undef and other unsupported constants are not immutable
coordinates.

## Proof integration and tests

Each extracted equality is an ordinary `Candidate`, with a singleton allowed
range. It enters the existing base-prefix and inductive preservation checks,
including the ordinary rejection and replay machinery. The affine producer
does not apply the octagon-specific basis preference. Duplicate equations are
recognized after modular constant folding and combining repeated terms,
including equivalent claims from the existing recurrence producer. This keeps
unaffected retained steps intact. The verifier still executes and checks
the original arithmetic and memory operations.

Unit tests exercise a non-constant affine recurrence, exact joining of two
branch images, loss of a relation on a disagreeing select image, unsupported
results, simultaneous phi swaps, multiple entries, forgotten truncation, and
equality normalization.
Additional domain checks cover symbolic outer parameters, nested loops,
transitive calls, property dependencies, and saturated relation bases.

Two new scalar C controls use the same weighted relation with arbitrary
branch choices and unsigned wrapping arithmetic. On both ILP32 and LP64,
`affine_hull_scalar_safe` changes from UNKNOWN on main to SUCCESSFUL at
induction depth one. Its false twin remains FAILED on both binaries at bound
two. The twelve original controls retain all their verdicts in both data models:
twelve FAILED configurations, two SUCCESSFUL configurations, and ten UNKNOWN
configurations. The five FUTURE safe programs still require fixed-cell or
region facts (and, for the outer-loop case, nested summaries); none is
promoted on the strength of a scalar-only implementation. No assertion or
program body in those twelve tests is changed.

## Bounded main comparison

For the fourteen affine controls, across their 28 configurations, two UNKNOWN
answers become SUCCESSFUL; all other answers agree. Aggregate observed wall
times were 53.432 seconds for main and 66.378 seconds for the implementation. The new scalar proof takes about three to four
seconds per configuration; the new false control also spends about three to four
seconds in the induction retry before its counterexample is reached.

The 21-task SV-Benchmarks comparison has seventeen `c/loops` tasks and
the four issue targets s4if, s5if, res2o, zero_sum_const1. Both binaries give
six SUCCESSFUL, three FAILED and twelve UNKNOWN answers. Every definitive answer agrees
with the task's expected verdict. No wrong or lost answer was observed.
Aggregate wall times were 7.924 seconds for main and 8.387 seconds for the
implementation; this small bounded sample supports no performance claim.
The four memory-oriented issue targets remain UNKNOWN.

Normalization prevents re-adding equivalent equations and preserves the
existing retained-step trace expectations.

Follow-up issues: #1849, #1850, #1851, #1852, #1900.
