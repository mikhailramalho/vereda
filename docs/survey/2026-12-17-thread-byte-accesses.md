# Threaded byte transfers and handle storage

Issue #2116 lists three kinds of program the thread encoding refused:
atomic instructions, the mem*/str* library calls, and pthread handles at
symbolic addresses.

## Atomics

The SC walker already encodes system-scope seq_cst loads, stores,
read-modify-writes and compare-exchanges; weaker orders and every fence stay
refused, including a weaker failure order on compare-exchange. The libvsync
tasks still stopped at their empty compiler barriers
(`asm volatile("" ::: "memory")`). Such a barrier has no effect on a
sequentially consistent machine, and every shared access is already volatile
in threaded programs, so the loader now keeps it until the inline assembly
pass removes it instead of refusing the program.

## Byte transfers

memcpy, memmove and memset get models that copy one volatile byte at a time,
linked only into threaded programs; sequential programs keep the walker's
range summaries. The string models (strlen, strcmp, strncpy, strcat, strncat,
memcmp, bcmp, bzero) were already byte loops. In threaded programs the walker
enters these models instead of summarising them, so each byte is its own SC
event: another thread can see a copy half done. Treating a whole call as one
event would hide such states and could prove a racy program safe. The memory
intrinsics clang emits become calls to the same models before optimisation.
Copy loops carry each byte's pointer provenance from load to store, so a
pointer copied with memcpy still points to its object.

The models copy forward (memmove backward when the destination is above the
source). A real library may copy in another order or in wider words, so a
property that depends on the order in which a racy copy becomes visible is
checked for this order only.

## Handle storage

pthread_create no longer needs its handle at a constant object and offset.
For a private handle array the walker proves at the create guard that the
cell is aligned and in bounds; a shared handle goes through the existing
shared-access ledger checks. A heap handle may be read only after a create
in that cell on every path that reads it. The audit that keeps thread
identities opaque now also matches loads at a symbolic offset in a handle's
object.

## free

free in threaded programs was refused unless the property was memory safety.
It is now admitted for every property: under valid-memsafety an invalid free
is a property violation, otherwise its possibility refuses the encoding.
Every shared access is checked against the frees in the complete ledger, and
a program with a free and more than one allocation is still refused when
freed addresses may be reused.

## Measurements

The 20 tasks the issue names, every property they declare except no-overflow
and valid-memcleanup (36 runs), with the BenchExec options (incremental BMC
and k-induction, the task's data model and property file), 60 s each, before
and after this change on main of the same day.

| Result | Before | After |
| --- | ---: | ---: |
| Correct TRUE | 5 | 6 |
| Correct FALSE | 0 | 3 |
| Wrong | 0 | 0 |
| UNKNOWN | 31 | 9 |
| Timeout | 0 | 18 |

New correct answers: pthread-ilp32-twins/malloc-long-array-ilp32
(valid-memsafety TRUE), pthread-lp64/malloc-long-array (valid-memsafety
FALSE, a write past the allocation), pthread-race-challenges/atomic-gcc-2
(valid-memsafety FALSE: the handle array size wraps to zero before the first
create) and pthread-race-challenges/per-thread-struct-in-array-race
(no-data-race FALSE). The six libvsync tasks now enter SC exploration and run
out of time at all three properties. The remaining refusals are mutex storage
or identity (the ldv-races pair and per-thread-array-join-counter-race, see
#2121), a handle index read from a shared global (reorder_c11_good-20), a
heap handle joined through a list node (slot-table) and thread-local storage
(thread-local-value-dynamic).

Native ASan and UBSan runs at both widths agree with every test pair. The
torn-copy false twins need a schedule inside the copy that the native replay
harness cannot force; their native runs are clean.

Follow-up issues: none
