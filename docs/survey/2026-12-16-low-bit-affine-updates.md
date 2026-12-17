# Exact affine updates and integer low bits (#1899)

The two bitwise accumulator tests lost their answers when #1833 removed
the nested accumulator summary. The new consumer computes a simultaneous
state transition for pure scalar loops. It needs no classification of
accumulators, induction variables or loop nesting patterns.

## Getting the update

After IR preparation, a function with a candidate scalar OR can use one
trailing-zero analysis for all its fields. Start each integer definition
at full width. Propagate decreases to users until every incoming edge
supports each phi. A first dynamic violation would require an earlier
operand violating its fact, even on a cycle. Unknown inputs and unsupported
producers give zero guaranteed bits. Extensions preserve partial counts
and extend a wholly zero source to a wholly zero result. Truncation caps
the count at the result width. These rules use wrapping arithmetic.

For a constant field or a field masked by a constant, its active width
must fit in the other operand's guaranteed zeros. This proves disjointness
before SCEV sees the OR. Input flag stripping and the encoder's independent
proof stay in place.

## Computing the result

SCEV evaluates completed inner recurrences at the enclosing latch. For
integer header phis still represented by their own unknowns, collect those
latch expressions as a vector F. Each component must be a sum of constants,
loop invariants and constant multiples of the unknowns. The other phis
keep the walker's ordinary SCEV evaluation.

Start with the simultaneous entry values. At bit j of the exact count
the map represents F applied 2^j times. Substitute the current state for
all parameters simultaneously when the bit is set, then compose the map
with itself for the next bit. This gives the final state modulo each
integer width even when two variables depend on each other. Using updated
components during a substitution would be incorrect.

The shortcut requires single header exits and exact constant counts
throughout the nest. It excludes calls, loads and stores, so there is no
intermediate check or effect to replay. The walker's small-loop cutoff
and nested count cap still apply. No inner iteration is walked or cut by
the user's unwind limit during exact composition. If projection or final
evaluation fails, the walker retains ordinary checking.

## Tests

At both word widths with --unwind 2 the bitwise twins report one summary
without unrolling. The safe twin verifies and the false twin fails
main.assertion.1. Both are now CORE. The overlap pair retains its answers,
as do the extension and odd-cycle pairs from #1893. A direct test checks
both header phis, shared uses, cast widths and refused producers. A
separate 257-step cycle checks simultaneous composition with wrapping
32-bit arithmetic and no inner loop.

Follow-up issues: none
