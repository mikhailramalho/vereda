# One rule for loops that leave their object

Two matchers proved that a loop ends because its accesses move through one
object. The first, `sentinelScan` in the termination analysis, took a byte
scan in a helper with one call, made from the entry function, whose block had
to store a zero into the scanned stack array first. The second,
`objectOffsetOrbit` in the ranking, took a header pointer moved by a constant
byte offset, and byte accesses that together covered the step. The argument
behind both was the same: an in-bounds access cannot move on for ever.

`leavesObject` in `src/analysis/termination.cpp` replaces them. It asks SCEV
for the address of each plain load and store of the loop, and keeps those that
happen on every iteration and whose address moves by a fixed step known not to
be zero. The way the address is computed, the callers and the stores around the
loop no longer matter.

With w the pointer width and g the largest power of two dividing the step, an
endless run gives such an access every address congruent to its first modulo g.
If the accesses together touch every residue modulo g, as one access does when
it is at least g bytes wide, the run touches address zero, which no object
holds. Nothing need be known of the object. Otherwise the run also reaches an
offset of at least 2^w - g, so the rule needs an object known to be no larger:
a stack or global object whose size the program fixes. If the object is not
known, the rule refuses.

A first version took every object to have at most PTRDIFF_MAX bytes, checking
only the globals. That was wrong. A 32-bit `mmap` of 2.2 GB holds both
addresses that a step of 2^31 visits, so the loop runs for ever, and that
version answered TRUE. It also refused every loop of a module with one global
over 2 GB.

The step is computed with wrapping arithmetic: no signed-overflow premise is
used. An index narrower than a pointer that may wrap is not a fixed step for
SCEV and is refused.

Four variants of a scan over a local array of two-integer records, reading one
field, are proved at both pointer widths: a moving pointer, an index, a
backward scan, and a step of either one or seven. So are scans of bytes with a
step of three, integers with a step of one and eight-byte integers with a step
of three, through a helper called twice. A helper that reads one field of
records it gets by pointer stays UNKNOWN.

The eight `termination_unsigned_*_safe` scans use a 32-bit unsigned index. They
were known gaps at both pointer widths and are now proved at 32 bits, where the
index is as wide as a pointer. At 64 bits they stay UNKNOWN, in files of their
own (`termination_unsigned_*_64_safe`). There the index wraps before the address
does, so the address has no fixed step, and in a large enough object the scan
could run for ever. A proof needs an upper bound on the object's size, which
this rule does not use.

Of 433 termination tasks, 95 used one of the old matchers. On 40 of these,
spread evenly, both versions answer TRUE for all, each in 0.2 to 0.4 s.

Follow-up issues: none
