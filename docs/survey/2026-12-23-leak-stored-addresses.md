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
update that finds the tag in memory. Integer globals and arrays that may
receive one stay in memory with a provenance per byte.

Heap blocks are scanned word by word, as roots already were. When the size of
a block is symbolic, the scan lists the offsets that stores and copies may
have written. If it cannot list them (a copy filled with a symbolic pointer,
for instance), it keeps an edge for any byte that may belong to an address.
A leak found that way is real; a proof becomes UNKNOWN. A block whose
pointers are all whole words, as stored, keeps the edges of the summary,
which are then exact.

A copy to an unresolved destination gave its pointers to every object it
might write, the null object included, and the null object counted as a root.
Such an edge now holds only where the copy writes that object. This was a
wrong proof on main (`leak_bytes_heap_move_false.c`).

## Results

@@TABLE@@

## Limits

- An integer register (no memory) that holds the only address when `exit()`
  runs is no root: still a wrong leak, as before.
- A declared pointer variable is read by provenance alone, as before, so a
  pointer moved past the end of its block, or whose last byte changed, still
  counts. Testing its address too gave the right answer on both but made
  `lockfree-3.1.i` four times slower (4 s to 18 s), so that is left out.
- Programs with threads keep the old rule.
- LeakSanitizer ran the tests natively at 64 bits only.

`leak_bytes_uintptr_flip.c` and `memtrack_typed_aggregate_return_false.c`
changed a pointer by `^ 1`, which still points into the block: LeakSanitizer
reports no leak. They now use `^ 0xff`. The second address in
`memtrack_address_path_safe.c` was the end of the block and is now inside it.

