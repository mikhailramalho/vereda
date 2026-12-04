# A heap object at a freed one's address (#753)

SV-COMP's memsafety/cmp-freed-ptr (ILP32, expected FALSE(valid-free)) gave
TRUE:

```c
y = safe_malloc(sizeof(*y));
intptr_t adressY = (intptr_t) y;
free(y);
x = safe_malloc(sizeof(*x));
intptr_t adressX = (intptr_t) x;
if (adressX == adressY)
  free(x);
free(x);
```

An allocator may hand the freed block back, and glibc does here, so the
second `free` is a double free. Vereda placed every object after the ones
before it, so no two objects ever shared an address. ESBMC did the same
until its #775 fix (commit 435349b042): the pairwise no-overlap constraint
of its address space now binds only while both objects are alive
(`__ESBMC_alloc`), which lets a new object take a dead one's place.
Vereda's objects are object/offset pairs, as ESBMC's are, so the same rule
fits.

A heap allocation may now start where an earlier heap object the path freed
starts, if it is no larger, and no object still alive starts there: the
freed object's roots (the objects that first took that space) and every
object recorded as taking a root's start since. Otherwise it is placed after
the others, as before. Allocations that take a freed start take no new
space, so `end` moves only where the new object went past it. Pointer
equality and the freed and dead checks still go by object, so a pointer
into the freed object stays invalid even where the new object has its
address (`deref_freed_reuse_fail.c`).

Two objects sharing an address shows only where the program compares
pointers converted to integers. InstCombine turned such a comparison into
one of the pointers, which compares by object and can never hold for two
objects: `(intptr_t)x == (intptr_t)y` directly, through a select or phi of
converted pointers, and `(intptr_t)x - (intptr_t)y == 0` through their
difference. So before InstCombine, each `ptrtoint` that, with another,
reaches a comparison through integer arithmetic, selects, phis and casts
goes through an opaque call (`__vereda_keep_address.N`), removed after it,
as `__vereda_keep_null` does for null choices. Only a module with such a
comparison (the module flag `vereda.address-compares`) lets objects take
freed addresses; every other program, including one whose only conversions
are the alignment check's or printf's `%p`, keeps the ordered layout and its
cost.

An address converted back to a pointer is looked up among the objects that
may hold it, and the search stopped at the first that surely does. Where a
new object took a freed one's start, that was the freed one, a false use
after free (`mem_reuse_live_from_address.c`); the search now goes on past an
object whose start a later one may share, and the later one, the one alive
there, wins it.

Results: cmp-freed-ptr gives FALSE_FREE. Four imported ESBMC tests that
were FUTURE now give ESBMC's verdict and are CORE: github_24,
github_9221_fail, github_10905_fail and memspace_freed_heap_reuse_fail.
Vereda's suite (1,515) and the other imported ESBMC tests keep their
verdicts. New tests: `mem_reuse_freed_address.c`, `mem_reuse_freed_select.c`
and `mem_reuse_freed_difference.c` (FALSE_FREE, TRUE on main),
`mem_reuse_live_address.c` (live objects, a larger object after a free, and
a local never take a freed address) and `mem_reuse_live_from_address.c`.

Cost, on the 461 SV-COMP memory-safety tasks (`--incremental-bmc`, 30 s, 20
at a time, main at 5408b408 and the branch side by side): the 297 tasks both
solved took 272 s against main's 275 s. Besides cmp-freed-ptr, two verdicts
changed, test-0220 and openNDS_1, each within 4 s of the limit; rerun three
times at 120 s, both binaries gave the same verdicts and times (29 s and
23 s). The scan per allocation goes over every freed heap object and the
objects that took its start, so a loop that frees and allocates many times
in a program comparing addresses grows quadratically; none of the tasks
showed it.
