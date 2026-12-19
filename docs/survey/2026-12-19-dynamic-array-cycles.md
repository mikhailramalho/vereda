# Repeated states with runtime-sized stack arrays

The memory audit for repeated states requires a fixed byte footprint.
On the private checked graph, keep the length symbolic and promote up
to eight cells per array. A single search covers all positive lengths
through that capacity. Each cell has a value and a written bit. Their
loop-carried values participate in the ordinary repeated-state check.
At each index, require an unsigned index below the actual length and
require a prior write before a read. These guards end paths only on
the private graph. The original termination proof sees every length.

## Scope

The allocation must execute at most once per activation. Accept a
direct base or a single spill to a private pointer slot whose lifetime
and reaching store are checked. Only null tests and single-index GEPs
with one simple aligned load or store are supported. The count and
index must have the target index width. Cells must have one integer
type of 8, 16, 32 or 64 bits. For a byte allocation, divide its size by
the cell stride and ignore any partial trailing cell. A typed allocation
already counts cells. Escapes, mixed types and repeated allocations
stay outside this transformation.

Zero or more than eight complete cells end that path in the private
search. Larger allocations are never truncated to fit. The restricted
probe for a dynamic allocation uses at most nine iterations, allowing
one complete traversal and a header revisit, subject to the user bound.
Other refusal sites retain their existing smaller probe. An open bound
or a failed search gives no termination evidence in either direction.

## Choosing the capacity

Promotion adds one value and one bit per cell and builds a linear
selection chain per dynamic access. Increasing the capacity also raises
the probe bound. Compare Release builds varying only
`recurrentArrayLimit`, with LLVM 23.1.6 and Bitwuzla on LP64. Times
are median verifier seconds from three runs of each termination-15
input with `--property termination --max-k-step 32`. Each found a
repeated state. The final columns use the ring regression with forced
lengths and `--max-k-step 17`.

| Cells | array14_alloca | array15_alloca | Ring of 5 | Ring of 9 |
| ---: | ---: | ---: | --- | --- |
| 4 | 0.029 | 0.029 | UNKNOWN | UNKNOWN |
| 8 | 0.061 | 0.067 | FALSE_TERMINATION | UNKNOWN |
| 16 | 0.208 | 0.225 | FALSE_TERMINATION | FALSE_TERMINATION |

Eight covers cycles of lengths five through eight missed at four.
Doubling again more than tripled the time on both array inputs.
With eight, the solver chose lengths seven and eight respectively.
The [earlier survey](2026-12-19-checked-input-cycles.md) recorded
UNKNOWN in 4.016 and 5.705 seconds.

The 32-bit and 64-bit regressions force each length from one through
eight. A nine-cell ring stays UNKNOWN at bound ten, as does a five-cell
ring at bound three. Other controls cover a global escape, reads
before writes, one-past accesses, a terminating traversal and a write
that breaks the cycle.

Follow-up issues: #2246
