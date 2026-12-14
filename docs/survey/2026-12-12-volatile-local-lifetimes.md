# Volatile local lifetimes in pointer walks

Issue #1081's example walks a caller's array and writes zero to a scoped
volatile array on each iteration. At a bound of three the walk cannot cover
all 1,000 possible iterations. Main already distinguishes arguments from
loaded roots in `anyIteration`. It admits the markers for this argument,
then `holdsNoPointers` refuses the write because LLVM counts a volatile
access as a potential disclosure of the address.

## Which uses can publish a local address?

For stack storage the walker implements a non-atomic volatile load by reading
memory and a non-atomic volatile store by writing the supplied value. Neither
operation passes its address to the environment. Capture tracking can
therefore stop at that operand. The test is per LLVM Use so a store of a
pointer still publishes the value, even if the same pointer is the destination.
All other uses keep their existing treatment, including returns and exhaustion
of the capture traversal. Atomic accesses and global exposure are unchanged.

The same distinction matters when allocating the stack object. Exposure
determines whether integer addresses and unexplained loads can resolve to it.
The walker's exposure query and the strict lifetime query now agree about
volatile address operands. The write audit still examines the stored type
and follows aliases. The strict query for loaded, integer-derived and mixed
symbolic roots does not inherit the callee audit's extra exceptions for local
integer round trips or unread slots. Argument roots still predate this frame.
Markers on known roots, free, realloc and stackrestore retain their refusals.

## Induction

The induction call audit separately rejected all markers in the loop's own
frame. A static entry allocation already exists at the header. Its markers
can be admitted when capture is excluded, the walker cannot observe an
expired lifetime (`mortal` is false), and exit-root tracking is off. Under
those conditions the marker handler leaves the state unchanged. The loop
write audit still accounts for the object's contents at an arbitrary header.
The existing rule for allocations created inside a loop stays in place.

## Checks

The transition unit exercises argument, known global, loaded, integer-derived
and selected roots with a volatile read. Ordinary and volatile stores of the
local address into the seed must both block potentially aliasing symbolic
roots. The new C pair reads a pointer before the loop and copies each element
through a scoped volatile array. The failing variant changes the third copy.

At both widths main returned UNKNOWN on the named example and the safe
copy. With the change the example returns TRUE and the copy proves at
induction bound one. The third-copy violation remains FAILED. The same
induction rule proves the existing scoped buffer test, previously marked
UNKNOWN. Each iteration initializes four bytes to one, sets a single byte
to two and adds it to its unchanged neighbor. The regression now requires
this proof. Across nine programs at two widths no definitive answer was lost.

Follow-up issues: none for #1081.
