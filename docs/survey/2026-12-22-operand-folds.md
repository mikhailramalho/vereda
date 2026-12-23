# Simplify matching bitvector operands

Compare matching concatenation prefixes by unsigned suffixes and matching
suffixes by the original ordering on prefixes. Distinct constant prefixes
decide order. Extend the common conjunct fold to either side of each AND.

An odd multiplier is a unit modulo two raised to the word width. Invert it
for constant equality and excluded values. Cancel matching odd multipliers
on both sides of equality. Keep even multipliers unchanged.

Restrict extension pushdown to complementary low words where the result
becomes constant. General pushdown made an ordinary extended XOR lowering
probe slower (90 to 114 ms) by rebuilding the operation at the narrow
width. The final version keeps the same 75,009 records as main on this
probe and took about 81 ms. For 15,000 complementary extended XOR terms,
construction and lowering took 121 to 72 ms with 120,007 to 60,010 records.

Three paired Release runs on 76baac707 included construction and Bitwuzla
solving of 400 constraints over 32-bit symbols for each independent fold.

| Probe | Main | Patch |
|---|---:|---:|
| Matching prefix | 119.6 ms | 119.8 ms |
| Multiply by seven equals thirteen | 6.35 ms | 4.58 ms |
| Opposite predicates sharing a right guard | 10.49 ms | 3.47 ms |

Without solving, lowering 15,000 odd equality terms took 69 versus 62 ms.
The equality benefit depends on how often callers actually solve them.
The direct solver equivalence checks cover widths 1, 2, 7, 8, 32 and 65.

Follow-up issues: none.
