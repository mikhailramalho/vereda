# Struct-field partitions for any stride (#317, first bullet)

#272 split a non-escaping struct array into one private array per field
only for power-of-two strides from 2 to 64. Other layouts fell back to the
byte model: a 256-element, 12-byte-stride array with symbolic reads and a
write took 6.2 s to solve and 205 MB on main, against 0.04 s for the
4-byte-stride control.

Power-of-two strides keep their shift path. Other strides split the actual
pointer-width byte offset `o` into `q = o / stride` and `r = o % stride`; a
byte in field `[f, f + b)` maps to `q * b + (r - f)` of that field's array,
and padding stays in the source object. `r` is a constant only when the
offset's strided range (which never wraps) proves it; otherwise each byte
is routed by guards on the real remainder, so a wrapped offset that reaches
another column still lands there. A whole access is projected at once only
when it provably fits one field. Layouts with a pointer field keep
provenance in every column, since a wrapped access can reach any of them.

Copies and loop summaries scale by the real stride. A summary over a
non-power-of-two layout also needs its step to be a multiple of the stride,
a resolved first column, and a source extent that cannot wrap; otherwise the
loop is walked normally. Typed loads and stores skip the source's whole-word
fast path while an offset still needs routing.

Rejected: dividing `o - f` (the subtraction can wrap into another residue
class) and routing by a static remainder only (wrapped offsets change
column). Both have tests.

Tests: safe/false C pairs at `-m32` and `-m64` for strides 12, 20, 24, 72, 96
and 128, long and pointer layouts, character access (falls back), an
out-of-bounds index, copies and zeroing, VLA summaries, symbolic modulus
indices and 8,192-row tables; LLVM pairs for wrapped accesses and summaries.
The C examples also ran under ASan and UBSan (64-bit). The tables safe test
runs out of the 4 GiB regression limit on main and takes 0.6 s here.

On 33 task/width configurations (the array_of_struct SV-COMP tasks, the
#272 tuple tests and the new fixtures; 20 s, two runs each way), no verdict
is lost, five fixtures gain one, and CPU drops from 521 s to 100 s. The
SV-COMP tasks tried gain nothing. The 32-bit symbolic-modulus case gets
slower (0.7 to 1.4 s).

Remaining under #317: pointer phis and selects, partial copies and fills,
and heap struct arrays.

Follow-up issues: #1058 (the other items stay in #317)
