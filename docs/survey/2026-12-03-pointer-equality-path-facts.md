# Pointer equality under the path's facts (#790)

Recorded 2026-12-03. Adopted.

Every value the encoder builds goes through `Encoder::assuming`, which
folds it under what the path's branches established (#539). The
one exception was pointer `==` and `!=`: that branch of `Encoder::instruction`
bound `Memory::equal`'s term and returned before the common `assuming` call.
It was written with the memory stage, before `assuming` existed, and was
missed when `assuming` was added.

In uthash_SFH_test9-2 (#758) every allocation that may fail adds its
success literal to the path guard, and `HASH_ADD`'s `if (!users)` compares a
pointer whose only null case is the first allocation failing:
`!malloc_succeeds#1`. The path's facts know that literal holds, but the
comparison never met them, so the only fold left was `Terms::conjunct`'s
scan of the guard, which reaches 64 links up. At bound 63 the literal
falls past it, the branch takes the contradictory guard, and the walker
builds a second hash table on that impossible path, merges it with the real
one and makes the table's sizes symbolic. A `memset` of the new buckets then
asks the solver for its length under a 1.5 MB guard, 137 s to find it
unsatisfiable, and the walk took 416 s and 7.9 GB.

With the comparison folded under the facts, `--unwind 63` walks in 1.1 s
(115 MB), as #790's diagnostic build with a 256-link scan did, while the scan
stays at 64. A diagnostic scan of the whole spine at bound 63 found only 18
lookups past link 64 in 2,950 calls, all for this comparison. Raising the
bound was not adopted: every `land` pays for the scan, and the path facts
already answer the question without one.

`--unwind 100` now takes 3.5 s and `--unwind 200` 15.6 s (580 MB); the walk
still grows about quadratically with the bound, short of the task's 1,000
insertions. That growth is #758's, not this fix's.

`tests/vereda/ptr_eq_old_allocation.c` compares a pointer to null 70
allocations after its own: the branch is now pruned (no check is made for
it), where main walked it and left the solver to refute it.
