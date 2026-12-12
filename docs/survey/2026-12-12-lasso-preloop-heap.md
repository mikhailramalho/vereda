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

The global address check supplies the same checked constant index and
stride arithmetic for heap addresses. Every intermediate offset must
fit, and a simple whole-byte integer access must also fit in full and
respect the allocator's alignment. A malloc load needs a dominating
store covering its entire range. A calloc starts with zero bytes.
This excludes a cycle justified by a choice of uninitialized data.

For each store in the loop and reachable callee blocks, collect each
distinct pair of base and byte offset once. Resolve a heap base through
the allocation's SSA binding. All other bytes retain their values and
initialization because the object stays alive and no other writes are
possible. Comparing these bytes, their initialization when tracked,
and the existing header registers therefore suffices to replay the
segment between two reachable visits.

Follow-up issues: Multiple independent allocations, richer pointer aliases and initialization by several partial writes remain outside this proof.
