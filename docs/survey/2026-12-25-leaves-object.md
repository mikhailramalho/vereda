# One rule for loops that leave their object

Two matchers proved that a loop ends because its accesses move through one
object. The first, `sentinelScan` in the termination analysis, took a byte
scan in a helper with one call, made from the entry function, whose block had
to store a zero into the scanned stack array first. The second,
`objectOffsetOrbit` in the ranking, took a header pointer moved by a constant
byte offset, and byte accesses that together covered the step. The argument
behind both was the same: an in-bounds access cannot move on for ever.

`leavesObject` in `src/analysis/termination.cpp` replaces them. It asks SCEV
for the address of each plain load and store of the loop, and accepts the loop
when one of them happens on every iteration and its address moves by a fixed
step known not to be zero. The type read, the way the address is computed, the
callers and the stores around the loop no longer matter.

With w the pointer width and g the largest power of two dividing the step, an
endless run visits every offset congruent to the first modulo g. One of them
is at least 2^w - g, hence at least 2^(w-1). No object of at most PTRDIFF_MAX
bytes has that offset, so the old demand that the accesses cover the whole
step is not needed. `malloc` and `alloca` give no larger object in Vereda.
clang does accept a larger global for a 32-bit target, and a step of 2^31 can
then stay inside it for ever, so the rule refuses a module with such a global.
The step is computed with wrapping arithmetic: no signed-overflow premise is
used. An index narrower than a pointer that may wrap is not a fixed step for
SCEV and is refused.

Four variants of a scan over an array of two-integer records, called in a loop
and once more, went from UNKNOWN to TRUE at both pointer widths: a moving
pointer, an index, a backward scan, and a step of either one or seven.

`ranking_zero_scan_refuse` expected UNKNOWN for a byte scan with a step of two,
as one byte does not cover the step. It now expects TRUE: a scan that skips the
zero can go on only by reading past the array, as an odd step already could.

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
