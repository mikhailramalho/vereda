# Global pointer slots in loop writes

A write through table[i & 3] can use any of four pointer slots. For a
helper, take the union across all direct calls. If any address is
unexplained or out of bounds, discard the whole result. A byval
parameter names a private copy, so its loads cannot be attributed to
the caller's table.

Enumeration stops at 64 offsets per GEP and 64 distinct slots across
all calls. Each call site has a budget of 256 distinct pairs of an SSA
value and an accumulated byte offset. These limits bound the cost of
expanding indices and following address expressions. Exceeding either
budget returns an empty result, never a partial set.

The walker reads each slot in the actual header state and checks that
the complete write set leaves it stable. The ordinary iteration still
executes the load. No partition or solver policy changes.

## Checks

On main at d3dec7bc6, pointer_write_loaded_pointer and its param
variant returned UNKNOWN. Both now prove at one on 32 and 64 bits.
Bounded 64-bit ASan and UBSan runs exercised all indices. The negative
case still fails. In a second negative test the third increment through
the second call violates the property. Both widths reach the failure
after inconclusive steps at one and two.

The unit test checks a pointer at byte offset one in a packed global
on both widths. Passing a table directly identifies its first slot.
Passing the same table byval returns no slots.

Follow-up issues: #15, #1100, #1782.
