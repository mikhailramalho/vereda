# Accesses through a pointer that may be null

Recorded 2026-12-03. Issue: #774.

## Cause

#774 traced busybox `dirname-1` (valid-memsafety, expected true) to a
FALSE_FREE. `safe_malloc` returns `ite(ok, p, null)`. Where the path does not
settle `ok`, a store through such a pointer was split into bytes, and each
byte written to both sides: on the null side, object 0 at offsets 0 to n-1,
the memory outside the program. A stored pointer's bytes there made
`pointers()` give object 0 edges to the objects it may point to, every
exposed one for a pointer read from memory. An unknown call writing the
memory outside the program (any call LLVM does not limit to its arguments)
then reached and havocked them all.

Two changes since have removed the task's own chain: #773 models `fflush`,
and the null check after `malloc` now settles the pointer on the path. The
mechanism stayed. In `tests/vereda/store_maybe_null.c` a pointer is stored
through an unchecked `malloc` result, then an unknown call makes `*x != 1`
reachable on main, under unreach-call where the dereference is no property.

## Change

A load or store through null is undefined, and the dereference check
reports it. `Memory::nonNull` takes the null arms out of a choice of
pointers, and `load`, `store`, `readBytes` and `writeBytes` use it: they act
on the other side only. A load then reads back what a store through the same
pointer wrote, as before (`mem_malloc_split.c`). Calls were already right:
`havocWith` writes nothing through null.

`exitsWithoutMemory` (#798, #799) also counts `abort` under
valid-memsafety: that property checks memory at `exit` and `_Exit` and at
main's return, but not at `abort` (`Walker::leaks`). An allocation whose
failure aborts at once is then taken to succeed under valid-memsafety too
(`malloc_failure_aborts_memsafety.c`), as `safe_malloc` in the busybox tasks
does. valid-memcleanup checks at `abort` and stays excluded.

## Measurement

`dirname-1` (valid-memsafety, `--incremental-bmc`, 120 s) gives no verdict
on main and with this change: argc goes up to 10000. `ctest -L vereda` and
the 916 imported ESBMC tests about pointers, allocation, lists, memory and
free pass.

Note: binaries copied out of the build directory lose the C library models
(`models-64.bc` is looked up next to the binary); `puts` and `fflush` then
have no body and havoc what they reach, which reproduced #774 on main for a
while.
