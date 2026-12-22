# Frame proofs skip reads that cannot reach the written object

## What grows

Last night's 60 s run of busybox-1.22.0 stopped 41 tasks while the walk was
still running. On cut-3, expand-2, od-3, ls-incomplete-2 and fold-1
(unreach-call) the walk at bound 1 takes 0.03 to 0.2 s, and the walk at
bound 3 does not finish. Most of that time is not spent building terms. It
goes into solver calls the walk makes itself: `Walk::provesFrame` asks
whether a summarised copy loop can read a byte it writes in another
iteration. Every one of these queries is UNSAT, and the hard part is always
`guard && object(source) == object(destination)` for a read effect:

| task (40 s run) | frame queries in `string()` | seconds in the read part |
|---|---|---|
| cut-3 | 8 | about 30 (single queries up to 17 s) |
| expand-2 | 10 | 28 |
| fold-1 | 8 | 36 |
| od-3 | 6 | 15, plus one cut off |
| ls-incomplete-2 | 6 | 10, plus one cut off |

The loop is `for (i < n) PUT(AT(i))` in the printf model's `string()`, under
`vasprintf`, whose buffer is a fresh object.

A small program shows the same growth: up to M argument strings set up as
`main`'s argv is, then C times a string `argv[idx]` copied into a fresh
exposed `malloc` by a summarised loop. Its walk time grows much faster than
M or C (table below), and nearly all of it is the frame query's read part.

## Change

When the written object is a constant (provesFrame always has one: it gives
up otherwise) and it is not among `Memory::candidates()` of the read
pointer, the read cannot meet it, and the read effect adds nothing to the
violation. The walk skips it instead of asking the solver.
`Memory::mayPointInto` exposes the test.

Why it is exact: `candidates(p)` follows constants, choices, header tags,
explained provenance reads (store chains, fills, lambdas and their copy
sources) and the choices `fromAddress` builds. An unexplained leaf adds
object 0 and every exposed object at the time of the query. Exposure is
fixed when an object is allocated, and `fromAddress` only ever decodes an
address to an exposed object, so the integer and environment provenance
arms, and objects allocated after the load, are covered. `prepare()` relies
on the same completeness: it flushes known bytes to the arrays only for the
candidates of an access, so an incomplete set would already make ordinary
loads wrong. The one place where a pointer term can still come to name a
later allocation is a deferred thread address (`Memory::deferAddress`, a
fresh symbol that a later scheduling step decodes). There the shortcut is
off. A symbolic destination object never reaches this code, and the
shortcut requires a constant one anyway.

Since a skipped disjunct is one the solver would have found unsatisfiable,
the frame proof gives the same answer, and the formula is unchanged:
`--dump-smt-only` gave byte-identical formulas, base against head, for the
504 tests of tests/vereda whose names mention copies, summaries, frames,
strings or printf and that dump within 30 s with their first RUN line.

## Numbers

Walk seconds on the scaling program (unreach-call, `--unlimited-k-steps
--k-step 2`, as the SV-COMP wrapper runs it):

| M, C | base | head |
|---|---|---|
| 2, 1 | 0.044 | 0.077 |
| 4, 1 | 0.135 | 0.043 |
| 8, 1 | 0.429 | 0.097 |
| 16, 1 | 1.264 | 0.235 |
| 32, 1 | 6.158 | 0.653 |
| 64, 1 | 31.97 | 2.036 |
| 4, 2 | 0.333 | 0.057 |
| 4, 4 | 1.783 | 0.092 |
| 4, 8 | 10.39 | 0.404 |
| 4, 16 | timeout (120 s) | 93.87 |
| 4, 32 | timeout (120 s) at bound 15 | out of memory (8 GB) at bound 15 |

From C = 16 on, the head walk gets past bound 8 and is then held up by the
other half of the same proof, the store effect (lead 4 below).

The regression test (M = 4, C = 8) takes 13.5 s on base and 1.6 s on head
with -m64, 6.9 s and 0.85 s with -m32.

The two performance trackers are unchanged: tests/esbmc/32_floppy.c.ll runs
235.43e9 instructions on base and 235.41e9 on head (median wall time of
three runs 70.0 s and 72.1 s, within the spread of the base runs, 65 to
73 s), and tests/esbmc-unix2/27_exStbFb.c.ll takes 2.97 s and 2.90 s. Both
give the same verdict as before.

This does not help the busybox tasks. There the read pointer is
`optarg = argv[optind]` with a symbolic `optind`, read through `va_arg`
after `vasprintf` allocated its buffer, and the buffer is a real candidate
of its integer arm (lead 1 below).

## Other leads

1. src/memory/memory.cpp:4487 (integer and environment provenance decoded
   at a load): the `va_arg` load of busybox's `optarg` decodes over every
   exposed object, the new `vasprintf` buffer included. Ruling that arm out
   needs the path fact that `argv[optind]` hits an initialised slot, which
   the solver derives through the whole memory. This is the cost behind all
   41 tasks; settling it would let their bound-3 walks finish.
2. models/printf.c `string()`: writing the narrow text with one `memcpy`
   removes the frame proof (tested). cut-3's bound-3 walk still did not
   finish, because walk-time queries in `Walk::strlenFunction` on the same
   decoded pointer remain. A `memcpy` may also add overlap checks, so
   verdicts are at risk.
3. src/driver/main.cpp:764 (`boundedUnrollLimit`): under
   `--unlimited-k-steps` folded loops may run 1024 iterations in one walk,
   which is why bound 3 reaches `vasprintf` at all (`--max-k-step 3`
   finishes bound 3 in 0.76 s). Changing it is a schedule choice, not a walk
   saving.
4. src/walker/walker.cpp provesFrame store effect: the store address is
   `ite(malloc_succeeds, d + i, null + i)` against the chosen concrete
   `here`, and the solver re-derives `malloc_succeeds` from the path for
   each copy. At C = 16 these queries double with each copy (67 ms to
   8.6 s). provesFrame already proves the entry guard settles that choice
   when it picks `start`, and the same proof could settle the store's
   choice. Expected gain: the head's remaining 94 s at C = 16.

Follow-up issues: none
