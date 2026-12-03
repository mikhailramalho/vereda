# valid-memtrack: stores that no longer hold, or never landed (#764)

`Memory::untracked` counts a live heap object lost when nothing holds a
pointer to it; `Memory::pointers` says what memory holds. Three
over-approximations there kept a node unlinked from a global list and never
freed counted as held, so `ldv-memsafety/memleaks_test13_2` and
`memleaks_test14_2` (expected `false(valid-memtrack)`) answered TRUE.

- A write through a pointer that may point into `head` moves `head`'s known
  bytes, `&node` among them, into the shared arrays. A later
  `head.next = &head` replaces the known byte, but the store in the arrays
  still counted. A store at a constant key with a known byte now does not.
- A store through a pointer that may point into several objects counted in
  each of them. For untracked's query it now holds the pointer in an object
  only where the index points into it.
- A pointer copied from memory (`next = e->next`) held every exposed object,
  heap objects included, with condition true. For untracked's query it now
  holds one only where its provenance is that object.

The last two keep their conditions whole in untracked's query; havocCall,
which builds them on every call without a body, keeps the 16-node cap of
#505. Both are needed: without either, `memleaks_test13_2` stays TRUE.

## Measurements

345 valid-memsafety tasks (all 95 of `ldv-memsafety`, 250 others at random,
sv-benchmarks of 20 Nov), `--incremental-bmc`, 60 s, 40 at a time on the
main machine, main e50abef4 against the change: three tasks became right
(`memleaks_test13_2`, `memleaks_test14_2`, `memsafety/lockfree-3.1`, the
last from a timeout), none became wrong, and three that took 45-58 s under
that load timed out.

On the box (`box/perf`, 3 runs, 120 s, CPU seconds, median):

| task | main | change | verdict |
|---|---|---|---|
| memleaks_test13_2 | 0.09 | 0.10 | TRUE (wrong) → FALSE_MEMTRACK |
| memleaks_test14_2 | 0.09 | 0.17 | TRUE (wrong) → FALSE_MEMTRACK |
| lockfree-3.1 | timeout | 2.39 | → FALSE_MEMTRACK |
| memleaks_test12-2 | 17.41 | 21.07 | TRUE |
| memleaks_test17_1-2 | 18.65 | 23.46 | TRUE |
| memleaks_test17_1-1 | 14.79 | 17.43 | FALSE_MEMTRACK |
| memleaks_test17_3 | 2.16 | 3.84 | FALSE_MEMTRACK |
| gpac_16Found | 11.55 | 11.48 | FALSE_DEREF |
| memleaks_test12-1 | 6.40 | 6.36 | FALSE_FREE |

Peak memory grows 15-40% on the slower ones. On `memleaks_test12-2` the
solver time is the whole difference (23.8 s against 28.8 s locally, same
build type); switching off either the uncapped conditions or the exact
condition on pointers copied from memory brings it back to 23.8 s, and
either also brings back the wrong TRUE.

Still open in #764: cycles and chains of lost objects, the temporaries
active frames keep at exit (`global-atexit-2`), `floppy.i.cil-3`, and a
store in the arrays at a symbolic index that a later store replaced.
