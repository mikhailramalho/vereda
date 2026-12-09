# Walker per-visit constants: only the region resume scan measures (#1244)

Issue #1244 lists six constant factors in `src/walker/walker.cpp` that were
traced in the code but not measured. This entry measures them and lands the
one that shows.

## Probes

Probe A is the one the issue asks for: one loop of K iterations holding an
assume, an assert, a checked load (`a[x]` with nondet `x`) and a call to a
bodyless function, run with `--unwind K+1`. Probe B adds three calls to a
defined function with four branches and an inner loop of two iterations, so
that each outer iteration also resumes a region after a return and enters a
loop. Probe C is a function with N call sites, each in its own block
(`if (x > i) s += h(x);`), which is the shape the `region()` item is about.

Walk time on the base binary (main at a6952a15, one pinned core, loaded
machine):

| probe | size | walk |
|---|---|---|
| A | 2,000 / 20,000 / 40,000 | 0.33 s / 3.42 s / 6.78 s |
| B | 2,000 / 20,000 / 40,000 | 1.59 s / 17.3 s / 36.0 s |
| C | 2,000 / 4,000 / 8,000 / 16,000 | 0.13 s / 0.29 s / 0.66 s / 1.46 s |

A and B are linear in K, at about 170 µs and 870 µs per iteration. The
issue's estimate of a few hundred ns per reached check is right, and that is
why the items do not show: an iteration costs a thousand times more, nearly
all of it in the term builder (`Terms::assumed` 35 %, `Terms::node` 15 %,
`Terms::make` 11 % of probe A).

## Shares

`perf record -e cycles:u --call-graph lbr` at K = 20,000; shares are of all
samples (the walk is 99 % of the run) and include callees.

| item | probe A | probe B |
|---|---|---|
| `assertion()` with `claim()`, its location and `trace.add` | 0.39 % | 0.13 % |
| `ir::callArgumentText` (assume and assert together) | 0.51 % | 0.11 % |
| `ir::location` (all callers) | 0.21 % | 0.12 % |
| `Trace::add` with a `SourceLoc` (assume and claim) | 0.44 % | 0.13 % |
| `tag()`: `SourceLoc::str` and the concatenation | 0.51 % | 0.41 % |
| `loop()`: `display()` with demangling | below 0.05 % | 0.31 % |
| `loop()` and `summarise()`: the `loopBounds` lookup string | below 0.05 % | below 0.05 % |
| `unwound()`: comment concatenation | below 0.05 % | below 0.05 % |
| `call()`: its own time and `memcmp`, the name compares | 0.81 % | 0.30 % |
| `region()`: its own time | 0.27 % | 0.31 % |

No item reaches 1 % of the walk on the probe the issue describes, so none of
them was changed. Together they are about 3 % of probe A.

Probe C is where `region()` shows. Each return from a call resumes the region
by scanning its block list from the start, so N call sites cost N²/2 pointer
compares: `region()`'s own time is 24 % of the walk at N = 16,000 and the
walk grows 2.2 to 2.3 times per doubling.

## Change

`FunctionInfo` now records where each block sits in its region's list
(`regionIndex`), and `region()` starts after that index instead of scanning.
A block that is not in the region still walks nothing, as before.

Probe C, base against new, walk time:

| N | base | new |
|---|---|---|
| 2,000 | 0.129 s | 0.126 s |
| 4,000 | 0.288 s | 0.296 s |
| 8,000 | 0.662 s | 0.549 s |
| 16,000 | 1.461 s | 1.063 s |

Peak memory is the same within 2 MB, the verdicts are the same. Probes A and
B do not move.

The whole output of the base and the new binary was compared on every third
test of `tests/vereda` (777 tests, 1,237 runs, 581 of them
VERIFICATION FAILED with a counterexample), after replacing times, peak
memory, temporary names, the binary's own path and the random uuid of a
witness: no run differs.

## Not done

Probe C spends most of its total time before the walk: IR preparation takes
0.23 s, 0.78 s, 2.8 s and 10.9 s for N = 2,000 to 16,000, 3.4 to 3.9 times
per doubling. The profile at 16,000 has `DominatorTree::dominates` at 61 %
of the run, called from `ir::writtenBeforeRead` (37 %) and from
`InstCombinerImpl::visitICmpInst` (45 %).

Follow-up issues: #1245 (IR preparation is quadratic in the number of guarded
call sites of one function, 10.9 s at 16,000 sites; `ir::writtenBeforeRead`
is item 2 there, the rest is InstCombine's own compare visit in LLVM). The
five other items of #1244 stay unchanged, each below 1 % of the walk.
