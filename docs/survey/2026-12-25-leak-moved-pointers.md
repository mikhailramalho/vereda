# Moved pointers in the exit leak check

The exit leak check read a declared pointer variable, and a pointer in a
register, by its provenance alone. A pointer moved out of its block still
counted as a reference, a wrong `SUCCESSFUL` for valid-memtrack (#2562).
Undeclared words and words in heap blocks were already tested by address.

Declared slots now take the same test as those words: the address their bytes
form must lie in the block. Register roots take it too, on their offset when
that is constant. Before the program ends, provenance alone still decides,
since the program can move the pointer back.

An earlier attempt asked for the offset of the loaded pointer, which selects
from a table of all bases, and made `memsafety/lockfree-3.1.i` four times
slower. The address test compares the stored bytes with the one block asked
about and needs no table, so no fact about stored pointers has to be kept.

User-space instructions, in billions:

| Task | Flags | Before | After |
|---|---|---|---|
| `memsafety/lockfree-3.1` | default | 8.24 | 8.21 |
| `memsafety/lockfree-3.1` | k-induction | 9.65 | 9.65 |
| `memsafety/lockfree-3.0` | `--unwind 6` | 3.32 | 3.66 |
| `memsafety/lockfree-3.3` | `--unwind 6` | 5.06 | 5.06 |
| `list-ext-properties/list-ext_1` | `--unwind 6` | 44.63 | 44.63 |
| `memsafety-ext2/split_list_test05-2` | `--unwind 3` | 24.19 | 24.19 |
| `memsafety-ext/skiplist_2lvl` | `--unwind 3` | 12.87 | 12.87 |

Thirteen more leak-heavy tasks stayed within 1%. No verdict changed.

LeakSanitizer counts an address from the start of a block to its last byte.
One past the end and one below the start are leaks. Its one exception is a
block of eight zero bytes with a pointer to its end, which it takes for the
cookie of an empty C++ array; Vereda reports that leak.

Follow-up issues: none
