# CI missed slow drift on main

`./vereda.py tests/esbmc/32_floppy.c` with no flags went from about 113-126 s to
156-168 s over 39 commits (cbb9ed60d..941c98507), and
`tests/esbmc-unix2/27_exStbFb.c` from about 2-2.8 s to 4.6-6.9 s. Each step passed
the bench job. Three gaps let it through.

1. CI ran 32_floppy only with its RUN line, `--ub-pointer-check=false
   --ub-div-by-zero-check=false --error-label ERROR` (about 25-40 s). The slowdown is
   in the walk with all checks on, the default, which no test ran.
2. `tests/bench.py` flagged a test only at 1.5x and 2 s more (or 4x and 0.5 s more),
   so +24% on a two-minute test never tripped it.
3. A pull request is compared only with its own base, so steps that each stay under
   the margins add up on main unseen.

## Changes

`tests/esbmc/32_floppy.c` gets a second, empty RUN line, so CI measures the default
flags as `esbmc/32_floppy@run2`. It gives the same verdict (FAILED, a NULL dereference
in `DriverEntry`) and took 150-158 s on a loaded local machine, under a 4096 MB
address-space limit with 1.4 GB peak; the first RUN line took 53-58 s there and 41 s
in CI, so the new one should take about 110-125 s in CI, well under the 300 s limit.

`tests/bench.py` adds a third time rule: when base's wall time is at least
`LONG_SECONDS` (10 s), head regresses above `LONG_RATIO` (1.15) times it, and improves
by the same margin the other way. Base and head run side by side on one runner, so a
long test varies little between them, and the bench job already runs any test that
crosses a margin once more and counts it only if it crosses again, so one noisy
sample cannot fail a pull request. Memory rules are unchanged. On the stats of two
main runs a week apart, the rule changes which 40 tests the job measures again (11
long tests slowed by 1.2-1.9x replace new tests of lower rank), not how many.

`tests/drift.py` compares two `$REGRESS_STATS` directories with bench.py's own
loader and rules, skipping tests whose verdict changed and tests whose fixture (RUN
flags and code without comments, as bench.py defines it) differs between the two
trees, which also drops renamed and new tests. The new `Drift` workflow runs it after
each successful Tests run on main against the main run from a week earlier (the
oldest younger one when there is none) and keeps one open issue labelled `perf-drift`
whose body lists the tests that drifted. It leaves the issue alone when nothing
drifted and only notes it when the reference numbers are missing.

## Thresholds

10 s keeps the tighter ratio to tests long enough that start-up and compile time do
not dominate; 26 tests of the suite are that long in CI. 1.15 sits under the 1.24x of
32_floppy; the rerun guards it against the noise of side-by-side pairs. On the real stats of
c53ae6ea6 and 745b3668e, a week apart, drift.py flags 31 tests, among them
`esbmc/32_floppy` (29.6 to 41.3 s, 1.4x, memory 1.5x) and `esbmc-unix2/27_exStbFb`
(0.8 to 4.7 s); with synthetic stats it flags a 12 s test slowed by 1.2x and not one
slowed by 1.1x. Suite runs on different runners are noisier than side-by-side runs:
consecutive main runs differ on 1 to 23 tests by these margins, so the issue can list
a test that only got unlucky, and a reader should confirm a row before acting on it.

Follow-up issues: none
