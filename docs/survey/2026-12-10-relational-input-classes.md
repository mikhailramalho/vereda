# Comparison-only input intervals

The explicit-state search split nondeterministic inputs into literal values
and one remaining class. That class could answer equality tests, but a
relational comparison forced the search to give up (#1065).

The existing equality search still runs first. A fallback sorts comparison
literals in one consistent signed or unsigned order, adding each literal and
one representative of every nonempty gap. Comparisons with literals have the
same answer throughout a gap. The gaps and singletons cover the entire target
bitvector domain, including signed endpoints and adjacent literals.

Representatives are used only for those comparisons. Abstract inputs still
cannot be computed on, stored, returned or retained at the next loop header.
Computed comparison bounds, mixed orders, helper calls and unsupported builtin
schemas remain unsupported. Exit status arguments must be concrete. The
fallback rejects startup callbacks, inline
assembly, operand bundles and poison-producing comparison flags.

A two-state reactive example changes UNKNOWN to TRUE at both data models;
its reachable-error companion still fails. This is a partial implementation:
abstract input intervals that persist to the next header and mixed signedness
remain outside #1065's supported slice.

The API tests cover 1,450 small-width interval and target-boundary cases,
including empty gaps, signed minima/maxima and computed-bound refusals. Five
focused configurations and 20 active scalar input/assume/switch imports pass.
The own suite passes 3,715 tests with five existing skips. That full run
preceded only moving the relational scan behind its mode guard; the focused
and imported tests were rerun on the final binary.
