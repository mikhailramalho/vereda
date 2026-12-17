# Sharing SC clocks across local steps

For #2078, first count distinct clocks in the tagged encoding of #2079.
Count a clock as visible if any ledger entry on it has a non-local kind,
including worker end. This estimates how many ranks local work consumes.
Some local entries still represent potentially observable calls and exits.

The first run used the tagged baseline fac4ebae7 and seven
ReachSafety-Concurrency tasks, ILP32, unreach-call,
unwind three. Clocks and continuation bits count declarations in the SMT
dump, assertions count SMT assert commands. Times are wall seconds for
one parallel run per version, including the front end, with a 100 second
limit. Both runs overlapped other work, so timings are indicative.

| Task | Visible | Clocks | Continuations | Assertions | Seconds |
| --- | ---: | ---: | ---: | ---: | ---: |
| Goblint 52 | 29 | 75 → 40 | 74 → 40 | 308 → 224 | 3.04 → 0.41 |
| mix001.oepc | 390 | 1013 → 413 | 1010 → 411 | 26043 → 20349 | 72.11 → 57.43 |
| mix001.opt | 334 | 861 → 357 | 858 → 355 | 22095 → 17293 | 53.39 → 48.34 |
| mix002.oepc | 299 | 741 → 320 | 738 → 318 | 20124 → 15957 | 50.09 → 46.76 |
| mix002.opt | 337 | 864 → 360 | 861 → 358 | 23530 → 18460 | 45.18 → 50.46 |
| mix003.oepc | 291 | 731 → 312 | 728 → 310 | 17801 → 14030 | 42.98 → 48.37 |
| mix003_power.opt_pso.opt_rmo.opt_tso.opt | 329 | 854 → 352 | 851 → 350 | 20477 → 15961 | 42.19 → 47.17 |

Both versions found all six counterexamples and reported incomplete
bounded coverage on Goblint 52. Three mix runs took longer despite
smaller formulas. The table uses the first tagged baseline run. In a
repeat under heavier load, mix001.oepc hit the limit and the other five
mix runs took 68 to 87 seconds.

## Paired comparison with rank ordering

Compare main 6bb71b89c merged with the rank comparisons from #2085
at 674f7f001 against the same combination with clock sharing and the
race fix at 70563e6d5. Use ILP32, unreach-call and unwind three for
both versions, with a 180 second limit per run. Run the six pairs in
parallel, one version at a time within each pair. Alternate which
version runs first down the table. Wall seconds include compilation.

| Task | First | Tagged | Shared |
| --- | --- | ---: | ---: |
| mix001.oepc | Tagged | 69.49 | 20.63 |
| mix001.opt | Shared | 41.65 | 17.93 |
| mix002.oepc | Tagged | 52.17 | 16.13 |
| mix002.opt | Shared | 46.96 | 17.73 |
| mix003.oepc | Tagged | 34.94 | 14.42 |
| mix003_power.opt_pso.opt_rmo.opt_tso.opt | Shared | 48.56 | 17.52 |

All twelve runs found the expected counterexample. Sharing clocks was
faster in each pair. This is one sample per task and version. The three
slowdowns above came from the earlier encoding and separate batches.

## Clock boundaries

Keep one pending clock across local calculations and private memory.
Use it for the next observation, then start another.
A local-only tail keeps its pending clock. A separate marker carries the
union of local guards, since the next observation may be disabled, on
another branch, or blocked. This also keeps a worker's first enabled
step after creation and all enabled steps before process exit. Both
balanced atomic exclusion and the dynamic ownership gate see the marker.

The local steps commute past foreign events until the next observation.
In reverse, expand a shared clock in local order immediately before its
observation. The stable trace sort preserves that order. Keep boundaries
at potentially shared memory, atomic operations, calls,
top-level returns and pointer decoding. In particular a heap
allocation can intervene between two address lookups. Deferred decoding
ends a group even when it occurs inside a local instruction.

A prefix may cut before an observation or leave a worker unstarted.
A potentially uninitialized private load needs a cut too because later
handle analysis can require initialization for completion. The replay
control checks consecutive worker assignments and their thread before
a failure while the creator can wait in join.

## Race intervals after clock sharing

For #2074 an access can start after the previous distinct clock in
its thread. A local marker just before the access can already carry
the access clock. Using the immediately preceding entry as the start
then makes the interval empty. Skip all entries on the same clock
without crossing a thread boundary. For the first clock, use creation
in a worker and zero in main.

Two threads reading different globals, doing local arithmetic and
writing the same global gave TRUE with both ordinary and volatile
locals. Both now give FALSE_DATARACE with the two writes as witness
targets. The join and mutex controls remain TRUE. The imported
00_race25 also exposes a read of x by one thread racing with a write
by another when the nondeterministic choice is zero. Its earlier
UNKNOWN record is obsolete.

## Lifetime markers

I also tried folding LLVM lifetime markers. This removed six more
clocks on each mix example. However the shared heap forwarding control
took 104 seconds in a paired run against 17 seconds on the tagged
baseline. Keeping lifetime calls as boundaries along with the other
calls brought it back to 20 seconds in the suite.

## Continuation per clock

The pull request bench then showed sc_shared_heap_forward_false at
3.58 seconds of walk against 0.68 on main. Almost all of it was the
final admission query, which proves no invalid shared storage. Each
of its disjuncts alone was fast; together they took about nine seconds.
Disabling clock reuse did not help. Giving local steps continuation
bits again did. Only observations and a thread's first step had one,
so a marker carried its predecessor's guard exactly. Now every new clock
gets its own continuation bit, while local steps reusing a clock still
add none. This only adds prefixes, so it is sound.

Walk seconds on this test, three paired runs each: 9.0 before this
change, 0.86 to 0.90 after, 0.90 to 0.97 on main.

The six mix tasks again, main 8264f85e3 against this branch, run side
by side, ILP32, unreach-call, unwind three, wall seconds including
compilation.

| Task | Main | Shared |
| --- | ---: | ---: |
| mix001.oepc | 84.88 | 25.59 |
| mix001.opt | 41.24 | 19.66 |
| mix002.oepc | 66.91 | 17.49 |
| mix002.opt | 50.77 | 17.34 |
| mix003.oepc | 48.48 | 17.35 |
| mix003_power.opt_pso.opt_rmo.opt_tso.opt | 40.66 | 15.68 |

All twelve runs found the expected counterexample.

Follow-up issues: none
