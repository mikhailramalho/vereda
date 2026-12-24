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
Only the exit check reads the tag. It is a filter: the word counts for block
x only if the address it forms lies in x. An integer tagged without need
costs time, not a verdict.

`ir/address_integers.h` finds these integers: every value computed from a
pointer conversion, through calls and returns, and every load or atomic
update that finds the tag in memory. The distance between two pointers is an
offset and gets no tag, nor does a load of a variable no address ever enters.
Integer globals and arrays that may receive one stay in memory with a
provenance per byte.

Heap blocks are scanned word by word, as roots already were. When the size of
a block is symbolic, the scan lists the offsets that stores and copies may
have written. If it cannot list them (a copy filled with a symbolic pointer,
for instance), it keeps an edge for any byte that may belong to an address.
A leak found that way is real. A proof becomes UNKNOWN if the solver finds an
exit where such an edge joins two live blocks and no root refers to the
second. A block whose pointers are all whole words, as stored, keeps the edges
of the summary, which are then exact, and so does a block the C library holds
(a `FILE`), whose bytes the program does not lay out.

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
| intact heap copy; the union of #2440 | SUCCESSFUL | SUCCESSFUL |

On 65 sampled valid-memsafety and valid-memcleanup tasks (uthash, list-simple,
list-properties, forester-heap, memsafety and its variants, busybox,
coreutils; incremental BMC and k-induction, 60 s) no verdict changed, and none
ended UNKNOWN for words that cannot be listed. The total time was 1642 s before
and 1649 s after. The two tasks that looked slower took the same time when
repeated three times.

Two early versions cost more. One tagged a load whenever the provenance of its
bytes was unclear, a plain counter included: `uthash_SAX_test10-3.i` then
compared that counter with 1000 blocks and went from 45 s to 98 s. The other
scanned the `FILE` of `open_memstream`, 14 times slower.

## Limits

- An integer register (no memory) that holds the only address when `exit()`
  runs is no root: still a wrong leak, as before.
- A declared pointer variable is read by provenance alone, as before, so a
  pointer moved past the end of its block, or whose last byte changed, still
  counts (#2562). Testing its address too gave the right answer on both but
  made `lockfree-3.1.i` four times slower (4 s to 18 s), so that is left out.
- Programs with threads keep the old rule.
- LeakSanitizer ran the tests natively at 64 bits only.

`leak_bytes_uintptr_flip.c` and `memtrack_typed_aggregate_return_false.c`
changed a pointer by `^ 1`, which still points into the block: LeakSanitizer
reports no leak. They now use `^ 0xff`. The second address in
`memtrack_address_path_safe.c` was the end of the block and is now inside it.

Follow-up issues: #2562
