# valid-memtrack, first step (#32)

Recorded 2026-12-03.

## Why

In the BenchExec run of 2 December (run 46948623690, main 8c062ba8), 477
MemSafety tasks expected `false(valid-memtrack)` and answered TRUE: Vereda
checked valid-free and valid-deref under valid-memsafety but not memtrack.

## What the check is

SV-COMP's valid-memtrack (`c/properties/valid-memtrack.md`) counts a block
tracked when a pointer to it (or one past it) is in a program variable,
global or on the call stack, or in a tracked block. Vereda checks it where
#736 checks valid-memcleanup: at the entry function's return and at `exit`
and `_Exit`. Not at `abort`, as ESBMC's SV-COMP wrapper, which passes
`--no-abnormal-memory-leak` for valid-memsafety.

`Memory::untracked` reports a live heap object that no pointer points to,
where the pointers are those `Memory::pointers` finds in memory: held by a
global, by another live heap object (not by itself, nor by a freed one), and
at exit by a local; at exit, also every pointer value bound in an active
frame (arguments and instructions, stale ones too). At main's return every
frame is gone, so main's locals keep nothing tracked: ESBMC, run with its
SV-COMP wrapper's flags, also reports `forgotten memory` for
`int *p = malloc(...); return 0;` in main (`memtrack_local_false`). At exit
without atexit handlers ESBMC checks nothing (its `exit` model assumes false
before the check); Vereda checks there, as the definition asks
(`memtrack_exit_false`). `Memory::pointers` over-approximates where pointers are (it
keeps stores later stores replaced, and a store at a pointer read from
memory counts for every exposed object), so the check under-approximates
the lost objects: it gives no false alarm, but misses an object held only by
other lost objects (a cycle, or the nodes behind a lost list head; the head
is reported). Where `Memory::pointers` cannot tell what memory holds, it
throws `Unsupported`; the check then reports nothing rather than turning the
verdict to UNKNOWN. With the new `integers` flag, a pointer made from an
integer counts as pointing where its address is
(`memtrack_integer_pointer`), as SV-COMP's definition asks.

A violation follows ESBMC: comment `dereference failure: forgotten memory`,
id `<function>.memory-leak.<n>`, one check per end, and the verdict
`FALSE_MEMTRACK`.

Two things elsewhere had to change for the check to raise no false alarm.
`promoteEntryGlobals` turns a global only main uses into a local of main,
which changes what is tracked at main's return; under valid-memsafety it no
longer promotes pointers. And the stdio models allocate each stream with
malloc, while glibc keeps every open stream on its list; a stream never
closed was a leak (`loop-industry-pattern/aiob_4.c.v+*-reducer`, four
expected-true tasks). The models now mark it with `__vereda_library_held`,
and `untracked` skips such objects. ESBMC instead returns a non-null sentinel
from `fopen` in SV-COMP mode. valid-memcleanup still counts an unclosed
stream, as before.

## Sample

sv-benchmarks f3feef51, run as BenchExec does
(`vereda.py --incremental-bmc -m32|-m64 --property-file valid-memsafety.prp`),
120 s limit, CPUs 20-39 and 60-79 of the main machine, main 90accad6 against
this branch:

| group | tasks | main correct | branch correct | branch wrong | timeouts |
| --- | ---: | ---: | ---: | ---: | ---: |
| Juliet, expected false(valid-memtrack) | 30 | 0 | 30 | 0 | 0 |
| Juliet CWE401, expected true | 30 | 30 | 30 | 0 | 0 |
| ldv-memsafety/memleaks_*, expected false(valid-memtrack) | 29 | 0 | 26 | 3 (TRUE) | 0 |
| ldv-memsafety/memleaks_*, other | 39 | 36 | 36 | 0 | 3 |
| other tasks the run got wrong for memtrack | 11 | 0 | 9 | 2 (TRUE) | 0 |
| other tasks main answered TRUE | 149 | 142 | 142 | 7 (TRUE, as on main) | 0 |

The last group (ldv-regression, list-simple, loop-industry-pattern,
memsafety-ext3, ...) is the false-alarm check: no expected-true task answers
FALSE_MEMTRACK. 65 tasks turn from wrong to right, none from right to wrong.
The misses: memleaks_test10-1, 13_2 and 14_2 store the pointer at an address
read from memory (`a->b->c->p = malloc(...)`) and free c, which
`Memory::pointers` counts for every exposed object, globals included;
`memsafety/global-atexit-2` exits with the lost object's pointer still bound
to a temporary of an active frame, a root at exit; `ntdrivers/floppy.i.cil-3`
was not looked at.

## Cost

The scan runs at each end only, under valid-memsafety only. On the sample,
the sum of wall times went from 225.5 s to 233.5 s (3.5 %), with both
binaries running at once for part of it. The largest change,
memleaks_test17_1-2 (expected true), went from 23.5 s to 30.2 s run alone:
its solve, with one more check, takes longer. The bench watch list
(`tests/bench.py --list`: esbmc/32_floppy, esbmc/github_10063_heap,
vereda/lib_expf_false, vereda/lib_sinf_false), which runs without the
property, shows no change.

Follow-up issues: #764 (full reachability: cycles and chains of lost
objects, stores at loaded addresses, temporaries as roots at exit).
