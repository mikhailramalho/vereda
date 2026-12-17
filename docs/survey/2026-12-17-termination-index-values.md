# Termination copy and index values (#1878)

The stride of a GEP over an array of 32-bit integers establishes only
four-byte alignment. For an odd index, bit two of the byte offset is also
set. That bit distinguishes the access from every even cell, including
one selected at run time.

The private termination copy now propagates LLVM KnownBits through integer
operations, sign extension or truncation to the GEP index width, scaling
and addition along the pointer chain. The transfers use modular arithmetic
without overflow promises. Unsupported producers and expressions beyond
the depth limit contribute unknown bits. General LLVM value tracking could
use facts such as pointer alignment that the walker need not enforce.
With equal-width aligned accesses, one conflicting known bit suffices to
exclude overlap. Every read and write participates.

Known bits alone cannot identify a cell. Two independent indices masked
with six have the same known bits and may or may not coincide. Group
variable accesses only by the exact sum of constants and scaled SSA
indices, recognizing repeated integer extensions or truncations of the
same value. For promotion each base must be an argument or entry-block
definition and the maximum possible byte offset must leave room for the
whole access. A loop instruction can produce different values each time
it runs. Its address still enters the disjointness test. The existing
initialization, lifetime and escape checks apply to all promoted cells.

## Measurements

Compared with 1ae21e21d, each of the new odd, negative and invariant C
cases changes UNKNOWN to TRUE at unwind one in both data models. The
even-index alias case still gives FALSE_TERMINATION at unwind four in
both. The direct IR test adds sixteen cases covering loads, stores,
possible overlap, independent indices and insufficient bounds. Each
checks that the original module remains unchanged.

The focused CTest selection for termination cells, indices and assumptions
had 51 passes and two existing skips for termination_private_cell_assume_safe.

Follow-up issues: #1831 (broader memory support), #1879 (partial initialization).
