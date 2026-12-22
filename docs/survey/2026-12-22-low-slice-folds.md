# Reassembling slices and aligned arithmetic

Low bits of a sum ignore a term whose trailing zeros cover the slice.
The same holds for a subtrahend and for bitwise OR and XOR, with the
dual rule for a complemented operand of AND. The constant probe and
ordinary extraction now use the same iterative slice walk. The zeros
analysis uses an independent worklist.

Join adjacent constant pieces and neighbouring extracts of one word
across one concatenation boundary. Preserve the object and offset split
for pointers on both data models. Matching right and left shifts discard
the fill bits even for an arithmetic right shift.

## Measurements

Release build against bb678c23e, six alternating pairs. A direct term
probe created 20,000 symbolic 32-bit words. For each word it extracted
the low byte of five aligned expressions (add, subtract, OR, XOR and
AND of the complement), formed two matching shift pairs and joined
both orders of adjacent 16-bit extracts with an 8-bit tag. Median build
time fell from 680 to 592 ms and retained records from 580,005 to
480,008. These counts include caches.

Three C controls unrolled 800 iterations of masked add, masked OR or
a matching unsigned shift pair with fresh inputs. Median walks remained
around 10 ms. SMT dump sizes were unchanged in these controls. There is
no established end-to-end speedup.

The direct regression checks folds against solver operators at widths
8, 17, 32, 64 and 129, including shifts by one and by width minus one.

Follow-up issues: none.
