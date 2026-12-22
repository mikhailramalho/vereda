# DWARF subobject paths

The counterexample printer locates both stores and pointer targets by walking
DWARF types at a byte offset. A single iterative walk now computes array
indices, descends through records and builds the C spelling. This removes 23
lines from src/ir/debug.h.

A store needs a whole scalar. It can use runtime dimensions, refuses a
covering bitfield and prefers the first union member that the write fills.
An address may name an aggregate. It requires constant dimensions when
indexing an array, skips bitfields and prefers the last matching union
member of the target type.
The shared stride check also declines a zero inner extent before it can
cause division by zero during address formatting.

Compared Release builds against 4b0b214ee at both pointer widths. Six fixtures
covered pointer values and omissions, VLA lengths, heap copies and pointer
witnesses. A local seventh put a union of two unsigned members and a bitfield
in a two-dimensional array of records. Both builds named the first union
member for the store, the second for the pointer, and omitted the bitfield
write. All 14 counterexample and result sections matched byte for byte.
All eight emitted YAML witnesses matched after removing UUIDs and creation
times.

Follow-up issues: none
