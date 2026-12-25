# Known bits of terms

The term builder kept two separate bit facts, the number of trailing zeros and
the number of unsigned bits, and added checks for single operators beside them:
constant masks in `extract` and `eq`, a scaled base plus a constant in `lshr`,
and a walk over slices that predicted where `extract` gives a constant. Set
bits, and bits above the lowest set one, were lost after one operator, so
`((x | 16) ^ y | 16) & 255` was not known to be nonzero.

`Terms::knownBits` now gives the bits of a term that are zero or one on every
path, as `llvm::KnownBits`, once per term and without recursion. A slice whose
bits are known is that constant, and terms that differ in a known bit are not
equal. Known bits also say which operand a slice or shift of a sum or mask
leaves unchanged. This replaces the trailing-zero walk, the slice prediction,
and the constant projection of long choices with its limit of 512 levels.
The range of a term still counts for its unsigned width: a remainder by 5 needs
three bits, which its known bits do not show.

Division, remainder and reads give no known bits. SMT division by zero is
defined and LLVM's functions assume it does not happen.

A high slice of a sum keeps the whole sum, even where an addend is zero in
those bits. Dropping it made the bytes of a stored `8 * x + 4` slices of two
terms, and they no longer joined back into the stored word. A constant next to
a slice joins it when the sliced term is known to hold that constant there.

A test with five assertions over values built in a loop left two checks to the
solver before and leaves none now. `bitvector/jain_2-1`, which has no answer in
60 s of CPU time either way, reached bound 1,821 before and 66,077 after. On 40
bit-level tasks and 10 others, no verdict changed.

User instructions for the front end and the walk at bound 6, without solving:

| Task | Before (G) | After (G) | Ratio |
|---|---|---|---|
| s3_srvr_1b.cil | 0.25 | 0.25 | 1.001 |
| transmitter.11.cil | 10.37 | 10.19 | 0.983 |
| minepump_spec1_product53.cil | 0.34 | 0.34 | 0.997 |
| Problem11_label51 | 3.47 | 3.55 | 1.024 |
| sll2n_append_equal | 0.27 | 0.27 | 1.001 |
| aws_linked_list_init_harness | 0.43 | 0.43 | 1.001 |
| standard_partition_original_ground | 0.26 | 0.26 | 1.000 |
| expand-2 | 0.72 | 0.74 | 1.025 |
| 43_1a irda old_belkin | 0.76 | 0.77 | 1.007 |
| sqrt_Newton_pseudoconstant | 0.27 | 0.27 | 1.001 |

Follow-up issues: none
