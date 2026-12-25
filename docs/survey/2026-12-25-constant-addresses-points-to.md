# Constant addresses in the points-to graph

The graph sees an integer cast to a pointer as a pointer to anything whose
address the program let out. It cannot tell which addresses an integer holds,
so one such cast made every stored pointer escape. `SIG_IGN`, `MAP_FAILED` or
`(void *)1` did this too, though no address went into them.

## Rule

A cast of a constant integer, in the default address space, exposes nothing
when memory places no object at that constant. These are the constants below
16, the alignment of every heap object, and those in the last page, which no
object reaches into. Only heap objects can start in the first page, and they
start at a nonzero multiple of 16, so none holds or ends at 1 to 15. Both
limits already governed the placement of objects. They moved to
`util/addresses.h`, which memory and the graph now share.

The pointer itself stays unknown. An earlier version gave it a complete, empty
target set, as null has. That was wrong: execution goes on after an access at
address 8 or -4, and memory outside the program keeps what is stored there. Two
threads writing address 8 were then proved free of races. As an unknown
pointer, what is stored through it still escapes, what is read through it is
unknown, and no user of the graph takes its targets as complete.

Every other constant keeps the old behaviour. Not having learnt an address is
no protection: `0x10000` can be where an object lies, and if the program
exposed that object, memory lets the constant reach it. The graph's escaped set
is smaller than the set memory lets a constant reach, so an unknown pointer
alone would miss that write. Constants from 16 to 4095 are in this group, as a
heap block may lie there in the model, though not on Linux.

## Measurements

Casts left in the prepared IR of 300 sampled tasks:

| | Tasks | Computed integer | Only constants, some not covered | Only covered constants |
| --- | ---: | ---: | ---: | ---: |
| Device drivers | 120 | 80 | 15 | 1 |
| Coreutils | 50 | 8 | 0 | 13 |
| Busybox | 40 | 0 | 0 | 0 |
| Threads (`pthread-ext`) | 40 | 0 | 0 | 0 |
| `goblint-regression` | 50 | 0 | 0 | 0 |

The rest have no cast, but for three drivers that gave no IR. So a constant
alone caused the escape in 29 tasks, and the rule covers 14. The others hold
2012, `0xffffffff` or kernel addresses.

Sixty tasks with constant casts only, 48 of them covered, ran for 60 s of CPU
time on main and on the change. No answer changed: 26 gave the same one (two UNKNOWN)
on both, in 493 s and 489 s, and 34 gave none on either. None of these tasks
gains today. The gain shows in `constant_address_race_safe.c`, where the
static race check now settles what took the search 3 to 5 s.

Follow-up issues: none
