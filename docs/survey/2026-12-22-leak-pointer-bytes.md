# Pointers held as bytes at exit (#2428)

The leak check (valid-memtrack) now follows LeakSanitizer's model for roots:
at an exit, a heap block is reachable when a root holds its pointer in its
bytes, every byte present and carrying that pointer's provenance, whatever the
declared type of the memory. Vereda never scans for integers that happen to
equal an address; it reads byte provenance.

## Causes

The exit case in the issue was a register root, not a memory one. Clang
marks a local whose address is passed to a call with a
`#dbg_value(ptr %p, DW_OP_deref)` record. `debugRootRecord` could not
describe it, which made the variable imprecise, so every value ever bound to
it (the result of `malloc`) stayed a root at `exit`, even after `p = 0`. Such
a record says the variable now lives in the local's memory, which the check
already scans as a stack root; it now gives the variable a null register value.

`Memory::trackLeaks` read roots only at the declared pointer slots of each
global or local (#1018), so a pointer copied into a char array, a struct's
byte field or a union member was no root at all, a wrong leak at main's
return. Each root's other pointer-aligned words now count too when all their
bytes carry the provenance of one heap object x and the address they form, in
order, lies in x (an interior pointer counts, as for LeakSanitizer). A flipped
or missing byte has integer provenance; swapped or shifted bytes of the pointer
keep x's provenance but form another address. Either way the word no longer
counts. Provenance alone was not enough: a review found the swapped copy.

## Results

Both widths, valid-memsafety:

| Program | Before | After |
|---|---|---|
| exit, one byte of the only copy flipped | SUCCESSFUL (wrong) | FAILED |
| exit, intact byte copy in a global char array | SUCCESSFUL | SUCCESSFUL |
| return, flipped | FAILED | FAILED |
| return, intact byte copy | FAILED (wrong) | SUCCESSFUL |
| struct byte field | FAILED (wrong) | SUCCESSFUL |
| union byte member | FAILED (wrong) | SUCCESSFUL |
| copy skipping a byte | FAILED | FAILED |
| bytes 0 and 1 swapped, or rotated by one | FAILED | FAILED |
| pointer in a global `uintptr_t` | FAILED (wrong) | FAILED (wrong), #2440 |

Five tests written for the declared-slot rule of #1018 now expect
SUCCESSFUL (renamed `*_bytes_safe`), as does `model_tag_global_bytes`;
`memtrack_typed_aggregate_return_false` keeps its loss by changing a byte.

On 40 sampled valid-memsafety tasks (20 expected valid-memtrack violations,
20 expected safe; incremental BMC and k-induction, 60 s) no verdict changed;
the total time was 334.5 s before and 334.3 s after. An earlier version that
also had the part below under "Not adopted" changed no verdict on 20 coreutils
and busybox tasks with integer casts either, and repeated runs of the slowest
finished one (cut, 17 s) were within noise. `32_floppy.c.ll` and
`27_exStbFb.c.ll`, which check no leaks, took the same time (62.0 s and 59.7 s;
0.82 s and 0.80 s).

## Not adopted

Keeping a pointer's provenance on an integer store of its exact address
(`g = (uintptr_t)p`), with integer globals as wide as a pointer no longer
promoted to locals of `main`, fixed the `uintptr_t` row. But a pointer read
back through a union then kept a freed object's provenance instead of
converting the address to the block allocated there since (#75), a wrong
FALSE; `leak_bytes_union_pun_safe` now guards that. The leak scan needs that
origin without pointer loads seeing it.

## Limits

Only pointer-aligned words of a root count, as LeakSanitizer scans them.
Edges between heap blocks still come from the per-object provenance summary,
so a reachable heap block holding some but not all bytes of a pointer still
keeps the target reachable.

Follow-up issues: #2440
