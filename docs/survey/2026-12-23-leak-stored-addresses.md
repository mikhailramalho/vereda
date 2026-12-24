# Leak check: addresses in integers and heap blocks (#2440)

The leak check at exit (valid-memtrack) now follows LeakSanitizer in the two
cases #2428 left open. A heap block is reachable when an aligned word of a
root, or of a reachable heap block, holds an address inside it.

## Causes

A pointer kept in an integer was a wrong leak. An integer store always wrote
integer provenance, and an integer global used only by `main` became a local
of `main`, gone at its return.

A pointer kept in a heap block was a wrong proof. Edges between heap blocks
came from a summary of each block's provenance, so one byte of a pointer was
enough to keep its target reachable, even after the other bytes had changed.

## Fix

Bytes of an integer that may hold an address get their own provenance tag.
Pointer loads treat it as integer provenance and convert the address again
(#75), so a pointer read back through a union never keeps a freed object.
Only the exit check reads the tag. The tag and the provenance only say which
words to test: a word counts for block x when one of its bytes may come from
x, or from a tagged integer, and the address it forms lies in x. The value
decides the rest. A byte written over a pointer may leave it in its block
(a cleared low byte of a pointer to the middle of a large block) or move it
out. An integer tagged without need costs time, not a verdict. An address
that lies in x in some layouts only does not hide the leak in the others.

`ir/address_integers.h` finds these integers: every value computed from a
pointer conversion, through calls and returns, and every load or atomic
update that finds the tag in memory, floating point included, since a union or
`memcpy` may put an address there. The distance between two pointers into one
object is an offset and gets no tag, nor does a load of a variable no address
ever enters. Any other distance may be an address: the pointer subtracted can
be null.
Integer globals and arrays that may receive one stay in memory with a
provenance per byte.

Heap blocks are scanned word by word, as roots already were. When the size of
a block is symbolic, or the list is shorter than the words of the block, the
scan lists the offsets that stores and copies may have written. If it cannot list them (a copy filled with a symbolic pointer,
for instance), it keeps an edge for any byte that may belong to an address.
A leak found that way is real. A proof becomes UNKNOWN if the solver finds an
exit where such an edge joins two live blocks and no root refers to the
second. A block whose pointers are all whole words, as stored, keeps the edges
of the summary, which are then exact, and so does a block the C library holds
(a `FILE`), whose bytes the program does not lay out.

The word rule holds only where the program ends: the return of `main`, `exit`,
`abort` or a failed assertion. The check also runs when any other function
returns, and there the program can still compute the address back: step a
pointer back from the end of its block, read an unaligned pointer in a packed
struct, or undo a mask. So at such a return every byte that may come from a
block keeps it, and every byte that may come from a tagged integer keeps all
blocks. A leak missed there is found at the end of the program.

The model may place a block above the 48-bit user addresses, where the top two
bytes are not zero. A zero the program writes there itself counts as the byte
the block's address has; the low 48 bits must still lie in the block.

A load at a symbolic index whose slots all hold the same bytes returned before
the bytes were written back, and the search for the tag then missed them. It
now writes them back first, on its own copy of the state.

A copy to an unresolved destination gave its pointers to every object it
might write, the null object included, and the null object counted as a root.
Such an edge now holds only where the copy writes that object. This was a
wrong proof on main (`leak_bytes_heap_move_false.c`).

## Results

Both widths, valid-memsafety:

| Program | Before | After |
|---|---|---|
| pointer in a global `uintptr_t`; at an offset inside the block | FAILED (wrong) | SUCCESSFUL |
| the same in an array, a linked list, a summarised loop | FAILED (wrong) | SUCCESSFUL |
| pointer copied byte by byte; returned by an atomic exchange | FAILED (wrong) | SUCCESSFUL |
| address masked, or moved out of the block | FAILED | FAILED |
| address of a freed block, reused or not by a new one | FAILED | FAILED |
| heap copy of a pointer, one byte flipped or missing | SUCCESSFUL (wrong) | FAILED |
| heap copy at a shifted offset, block of symbolic size | SUCCESSFUL (wrong) | FAILED |
| `memmove` in a block of symbolic size, then the copy cleared | SUCCESSFUL (wrong) | FAILED |
| heap copy of a pointer past the end of its block | SUCCESSFUL (wrong) | FAILED |
| overwritten fill that cannot be listed (64 bits) | SUCCESSFUL (wrong) | UNKNOWN |
| low byte of a heap pointer overwritten, still in its large block | SUCCESSFUL | SUCCESSFUL |
| the same in a block of 8 bytes; a top byte changed | SUCCESSFUL (wrong) | FAILED |
| address rebuilt from its distance to null or to a local; copied through a `double` | FAILED (wrong) | SUCCESSFUL |
| function returns while the heap holds the end of a block, or an unaligned pointer | FAILED (wrong) in an early version | SUCCESSFUL |
| the same for the end of a block, a masked address or unaligned bytes in integers | FAILED (wrong) | SUCCESSFUL |
| top half-word of a heap pointer set, then cleared (64 bits) | SUCCESSFUL | SUCCESSFUL |
| address read at an unknown index where every slot holds it | FAILED (wrong) | SUCCESSFUL |
| intact heap copy; the union of #2440 | SUCCESSFUL | SUCCESSFUL |

On 65 sampled valid-memsafety and valid-memcleanup tasks (uthash, list-simple,
list-properties, forester-heap, memsafety and its variants, busybox,
coreutils; incremental BMC and k-induction, 60 s) no verdict changed, and none
ended UNKNOWN for words that cannot be listed. The total time was 1642 s before
and 1649 s after. The two tasks that looked slower took the same time when
repeated three times. After the change to the word test it was 1666 s and
1664 s, again with no changed verdict. The tasks were not run again after the
change at function returns.

The tests with a leak check (949 runs) execute 4% more instructions
than before. Two of them were much slower in a first version:
`memtrack_list_linked` (8 times the instructions and 4 times the memory of
main) and `skiplist_join_guards_safe` (2.3 times the instructions). Neither
stores an integer that holds an address. In the first, most of the extra terms
came from listing the offsets of stores in blocks of constant size. A store
through an unresolved pointer has a symbolic offset, so a list head of two
words was read at every such offset too, its declared pointers a second time.
The scan now takes the shorter of the two complete lists, the store offsets or
the words of the block. The rest came from the test of each word. It compared
the provenance of every byte with every target and subtracted each base; it now
tests only the address, with the comparisons an address conversion makes.

| Test | Instructions: main, first version, now | Solving time: main, now |
|---|---|---|
| `memtrack_list_linked` | 17.9 G, 150.8 G, 24.9 G | 4.3 s, 6.1 s |
| `skiplist_join_guards_safe` | 41.1 G, 94.3 G, 44.1 G | 12.1 s, 13.0 s |

With the word rule at every return as well, these two took 19.0 G and 53.2 G.
The first grew because its formula now holds the edges of main at each return
and the words at the end.

Two early versions cost more. One tagged a load whenever the provenance of its
bytes was unclear, a plain counter included: `uthash_SAX_test10-3.i` then
compared that counter with 1000 blocks and went from 45 s to 98 s. The other
scanned the `FILE` of `open_memstream`, 14 times slower.

## Limits

- An integer register (no memory) that holds the only address is no root
  wherever leaks are checked: at `exit()`, and at the return of any function
  called meanwhile, as in `x = (uintptr_t)malloc(4); f(); free((void *)x);`.
  The same goes for an address passed or returned in an integer register, a
  small structure included. Still a wrong leak, as before.
- An integer the program only compared with an address, not computed from it,
  is not known to hold one: a wrong leak, as before.
- A declared pointer variable is read by provenance alone, as before, so a
  pointer moved past the end of its block, or whose last byte changed, still
  counts (#2562). Testing its address too gave the right answer on both but
  made `lockfree-3.1.i` four times slower (4 s to 18 s), so that is left out.
- A masked address stored through a pointer type (an xor-linked list) while a
  function returns is still a wrong leak, as before: the pointer made from the
  masked integer has no block and no tag.
- A block above the 48-bit addresses is still a wrong leak at 64 bits when
  arithmetic cuts its top bits (a 48-bit bit-field, a shift left and back by
  16): only top bytes written apart from the address count as zeros.
- A program that ends in `abort()` or never ends reports no leak whose address
  some byte may still hold when a function returns.
- Programs with threads keep the old rule.
- LeakSanitizer ran the first tests natively at 64 bits only, and the tests of
  overwritten bytes, distances and doubles at both widths.

`leak_bytes_uintptr_flip.c` and `memtrack_typed_aggregate_return_false.c`
changed a pointer by `^ 1`, which still points into the block: LeakSanitizer
reports no leak. They now use `^ 0xff`. The second address in
`memtrack_address_path_safe.c` was the end of the block and is now inside it.
`memtrack_typed_address_false.c` ended in `abort()`, which valid-memsafety does
not judge, so only the return of a function reported its address outside the
block, though the program could still compute it back. It now ends in
`return 0`, where the leak is certain.

Follow-up issues: #2562
