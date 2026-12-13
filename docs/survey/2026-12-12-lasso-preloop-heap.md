# A fixed heap object in a repeated loop state

For #1083, part of #39. A loop toggling the second unsigned word of
a two-word allocation between zero and one reached its unwinding bound
on main. The input audit rejected the pointer slot emitted by clang.
After promotion, the walker also required every nonlocal access to be
rooted at a global. Accepting the allocation alone would be unsound.
A loop writing zero, one, then three and exiting can have identical
header registers on every visit.

## Reachability and lifetime

Both audits now follow every use of a single direct allocation in main.
The input check also follows loads from a private pointer slot with one
dominating store of the allocation result. The existing checks for
lifetime, initialization and alignment still apply to that slot.
The prepared graph must expose the allocation directly. Neither graph
can pass the pointer to another call, return it, convert it to an
integer or publish it in memory. This also excludes free and realloc.

The allocator must have the expected declaration and positive constant
size arguments. Checking the product by division before multiplying
keeps it within the target's signed pointer range. The allocation block
must lie outside every reachable cycle, including irreducible ones.
A direct comparison with null must branch so that the success edge
dominates every cyclic block in main and every heap address computation
and access. Thus a visit cannot use a failed allocation, and no later
visit can replace the object. The ordinary allocation and branch models
still govern the prefix.

## State equality

The same address audit checks globals, entry arrays and heap objects.
It bounds each scaled index and the full width of the final access,
including alignment. Heap and global offsets must be constant. Stack
arrays can also use the bounded masks admitted by #1751. Each malloc
load needs dominating stores covering all its bytes. A calloc starts
with zero bytes. This excludes a cycle justified by a choice of
uninitialized data.

At the header, take the union of the byte ranges that loads in the
loop and reachable callees can observe. Each pair of base and offset
appears once. Resolve the base through the encoder in the current
activation. Private arrays belonging to a called function are created
and initialized afresh, so only its global reads contribute. The
permitted memcpy sources are immutable global initializers.

With equal header registers and equal observable bytes, replaying the
same choices gives the same addresses, loads, branches and stores.
Writes to unread bytes cannot affect the replay. The mixed-storage
twins implement a three-bit counter with one bit in each storage
kind. The safe twin exits at seven. The other repeats after eight
steps. Dropping any bit would admit a false repetition before seven.

Follow-up issues: #1766 (several independent allocations and richer pointer aliases).
