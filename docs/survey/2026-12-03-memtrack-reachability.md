# valid-memtrack: reachability from the roots (#764)

`Memory::untracked` took a heap object as held whenever a live heap object
pointed to it, so objects held only by other lost objects were never lost: a
cycle whose last outside pointer was dropped, or the rest of a list behind a
lost head (only the head was reported). Where heap objects point to others,
it now takes the least fixpoint of reachability from the roots (static
objects, locals when they count, the registers at exit). Each heap object in
such an edge gets a fresh Boolean reach and a fresh rank, a bit-vector wide
enough to number them, with

    rooted(x) or (reach(y) and live(y) and y points to x, some y) => reach(x)
    reach(x) => rooted(x) or (reach(y) and live(y) and y points to x
                              and rank(y) < rank(x), some y)

The first makes reach a closed set containing the roots' targets, the second
gives every object in it a chain from a root with decreasing ranks, so reach
is exactly the least fixpoint, and the constraints are always satisfiable
(ranks by distance from the roots). A heap object the C library holds (an
open stream) counts as a root while live. Without heap-to-heap edges the
formula is the one before.

## Measurements

On the 345 valid-memsafety tasks of the #764 sample (60 s, on top of #784)
no verdict got worse; `memleaks_test12-2` finished in time instead of
timing out. Timed on the main machine with nothing else running (both builds
Release with mimalloc, the two runs of a pair side by side on two cores, 3
pairs, median CPU seconds), #784 against this change:

| task | #784 | change |
|---|---|---|
| ldv-memsafety/memleaks_test12-2 | 30.11 | 20.59 |
| ldv-memsafety/memleaks_test17_1-2 | 36.03 | 31.70 |
| ldv-memsafety/memleaks_test17_1-1 | 27.16 | 30.33 |
| ldv-memsafety/memleaks_test17_3 | 7.69 | 4.31 |
| ldv-memsafety/memleaks_test18_2 | 5.60 | 6.25 |
| ldv-memsafety/memleaks_test18 | 6.71 | 7.18 |
| memsafety/lockfree-3.1 | 4.03 | 10.19 |
| memsafety/test-0102-2 | 11.21 | 11.97 |
| memsafety-ext2/length_test03-2 | 7.11 | 5.68 |
| memsafety-cve/radare2Fixed | 5.04 | 4.78 |

Six other tasks under 3 s did not change. The solver time moves both ways,
as it does for most changes to the formula's shape.
