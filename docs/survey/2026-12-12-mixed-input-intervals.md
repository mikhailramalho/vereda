# Exact input classes for mixed integer comparisons

The earlier #1065 implementation could prove loops with one comparison
order. It abandoned the interval search as soon as it saw both signed and
unsigned predicates of the input type anywhere in the module. Even an
unrelated state test could trigger that rejection. The failure-bound search
only tried equality classes.

## Partition

Keep the equality search first. For the relational search, sort all integer
comparison literals and switch cases of the input type by unsigned bit
pattern. Emit each literal as a concrete singleton and each nonempty gap,
including the two ends, as an abstract class. If any signed comparison is
present, split a gap that crosses the sign bit at the signed minimum.
Unsigned order runs from zero to all ones. Signed order visits the upper
half of that sequence first, preserving order within each half.

Thus every gap lies on one side of every comparison literal in each
required order. Equality and switch cases miss every gap. Testing its
first member gives the exact result for either operand position. The sign
cut creates no new concrete literal, even if a gap contains one value.
All endpoints use the input bit width. The search takes a predecessor only
for a nonempty preceding gap and never increments the unsigned maximum.

The interpreter still rejects arithmetic, stores, computed bounds and
returns involving an abstract input. A false assumption stops that path.
Only a literal choice can continue to the next header, where every state
component must be concrete. Consequently every accepted transition is
independent of the representative. The same partition can supply a
failure depth for ordinary BMC, which must validate the violation before
reporting it.

## Checks

The mixed-order oracle enumerates every pair of comparison constants for
widths one through five and compares the search with direct enumeration
of the input. Together with the existing cases this checks 2,814 intervals.
A separate backedge check isolates the signed minimum in a singleton gap.

In the C twins, 3 toggles a state bit. The assumption admits negative
inputs and positive inputs from 2 through 6. On the second iteration a
nonnegative input whose unsigned value exceeds 6 is impossible, while
a negative one such as -2 reaches the error in the other twin.

At both data models the safe twin changed from UNKNOWN to TRUE with two
reachable states. The failing twin retained FALSE_REACH with BMC starting
at bound 2. All other explicit-state C sample verdicts were unchanged.

Follow-up issues: None within the comparison-only scope of #1065.
