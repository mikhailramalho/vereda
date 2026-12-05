# Two bench regressions of evaluated exit headers

The bench job of the exit-header change (2026-12-04-incremental-exit-header.md)
flagged two tests against main 25febe36, both with default flags:
esbmc-unix2/27_exStbFb (solve 31.03 to 138.00 s, peak 820 to 1908 MB) and
esbmc/11_cars (7.65 to 13.71 s). The uthash case in
2026-12-05-uthash-exit-header-solve-mode.md was a change of solving path.
Neither of these is: each has its own cause in the walk, and each is fixed
there.

## Setup

Base 25febe36 (main), head 329bbfd5 (the pull request before these fixes).
Release builds with LLVM 23.1.6. Local runs are pinned one core each to
CPUs 40-59 with the other runs of a table going at once, so local times
are only compared within a table; the perf machine gives the final
numbers.

## 27_exStbFb: check markers made strcmp's header stateful

| Local, bound-8 solve s | default | `--incremental-solver` |
| --- | ---: | ---: |
| main | 109.2 | 120.8 |
| head | 397.9 | 128.4 |

Both builds walk the same bounds (1, 2, 4, 8) with the same check and
symbol counts, and both decide bound 8 with `decideNonIncremental`: the
walk is not resumable there. So the solving path is not the cause. The
dumped bound-8 formulas differ, though (1,820,605 against 1,825,413 bytes,
with diverging definitions from the strcmp loops on). The headers the
change treats as stateful in this test are those of strcmp and strstr,
for one reason: the `__vereda_check_deref` call before each load. strcmp's
header otherwise loads two bytes and compares them, which the change
keeps on the old cut. With pointer checks on, every strcmp loop cut at the
last bound evaluated one more header, with its loads and checks.

A check marker adds a property, not a program effect, so `testedBody` now
skips `__vereda_check_*` calls as it already skipped the local markers.
The head's bound-8 formula is then main's, byte for byte once symbols are
renamed in order of appearance, and the local solve is 89.2 s against
main's 90.3 s in the same table (86.3 against 86.8 s with both fixes). `incremental_exit_header_check_marker`
pins the cut: strcmp on "ab" still needs bound 3.

## 11_cars: a replayed header made new symbols

| Local, bound-12 solve s | default | `--incremental-solver` | `--fresh-solver` |
| --- | ---: | ---: | ---: |
| main | 19.7 | 20.0 | 14.9 |
| head | 36.7 | 36.3 | 18.8 |

11_cars's header calls `nondet()`, a defined function, so it is stateful by
the change's rule, and the walk stays resumable to the end. Both builds
solve every bound with `decide` on the same incremental solver, and
`--incremental-solver` changes nothing, so this is not the uthash cause
either. The head's walk counts three symbols per bound where main counts
two. A larger bound restores the checkpoint taken before the header and
walks the header again, and `Encoder::fresh` kept counting, so the
replayed nondet call got a new symbol and every term built on it was new.
The resumed solver kept the old copies from each bound. With
`--fresh-solver` the gap shrinks to what the extra header evaluation adds
to the formula (18.8 against 14.9 s).

The encoder now records the fresh numbers from the checkpoint to the end
of the header it owns, and the replay after a restore takes those numbers
again in order, so it builds the same terms. Everything made after the
header still gets a new number. The replayed values are the same values,
since the header is walked from the same state, and so the names mean
what they meant before; with that the head's last bound solves in 19.3 s
and 19.5 s against main's 19.4 s and 19.3 s locally, at 28 symbols
against 27. `incremental_exit_header_replay_symbols` pins the count (3
symbols at bound 2; the pull request before this made 4).

Restoring the whole counter was tried first. It fixed 11_cars just as
well, but it gave the numbers of the abandoned suffix (the code after a
cut loop) to other values in the resumed walk. That is sound, since the
abandoned terms are only definitions over free symbols and the lemmas
`decide` asserts are entailed by the global constraints, but it hurt
27_exStbFb: its bound-8 formula was main's up to names, yet the solve took
248 s against main's 92 s locally, while with `--fresh-solver` both took
171 s. On the resumed solver, sharing variables with unrelated earlier
terms costs more than it saves, so only the replayed header reuses names.

## Perf machine

`box/perf --tests`, base 25febe36 against head 64f32bca, three runs of
the two tests (one base/head pair each). Medians, min-max in brackets.

| Test | Base solve s | Head solve s | Base peak MB | Head peak MB |
| --- | ---: | ---: | ---: | ---: |
| 27_exStbFb | 31.48 (31.07-31.57) | 31.39 (31.17-31.90) | 809 (807-814) | 807 (806-808) |
| 11_cars | 7.68 (7.66-7.70) | 7.84 (7.83-7.88) | 80 (75-80) | 78 (70-82) |

Before these fixes the same job gave 138.00 s and 1908 MB for 27_exStbFb
and 13.71 s for 11_cars. 27_exStbFb is now within noise. 11_cars stays
about 2% (0.16 s) slower, outside the spread: the head's last bound still
holds one more header evaluation and its exit, which is what the change
means to add. Results: `~/box/perfdata/results/20261205-044518-25febe36-64f32bca`,
`20261205-044607-25febe36-64f32bca` and `20261205-044648-25febe36-64f32bca`
on the perf machine.

## Tests

`ctest -L vereda` passes (1,985 tests, one skipped as on main), and so do
the 493 imported tests matching loop, incremental, strcmp, while or for_.
