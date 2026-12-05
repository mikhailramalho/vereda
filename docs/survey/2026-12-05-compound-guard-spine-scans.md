# Sharing guard searches

#972 follows up the ps3 slowdown from [the SV-COMP run][run]. Three paired
box runs put pre-#851 ps3 at 6.39 s CPU and landed #960 at 7.95 s. Carrying
only #960's product-range fix through the bisect avoids its known timeout.
The main remaining jump is #923: 6.91 to 8.27 s, mostly in walking.

#923 searches the same guard separately for a compound condition and its
children. The fix searches once, keeping the same first matches, whole
condition priority and 64-step limit. It changes no facts and adds no cache.

Main 6fc617b5 and fixed 47b3f7da used matching Release builds and `box/perf`:
three pairs on performance cores 0/1, alternating cores, 60 s CPU and
6144 MiB per process. Median CPU seconds and min/max ranges:

| Task | Main | Fix | Verdict, both |
|---|---|---|---|
| ps3 no-overflow | 8.02 (7.96-8.46) | 7.38 (7.25-7.75) | FALSE_OVERFLOW |
| ps4 no-overflow | 21.00 (20.97-21.10) | 20.82 (20.73-21.11) | FALSE_OVERFLOW |
| md-cluster, unreach-call | 4.59 (4.58-4.62) | 4.57 (4.55-4.59) | FALSE_REACH |

ps3 improves about 8%; the other ranges overlap. All 513 ps3 query dumps
match main, with identical checks and FALSE_OVERFLOW at bound 1025.
The six focused units, 2159 own configurations (four existing skips) and
52 active imported guard tests pass. Cases cover deep and missing facts,
negation and the search limit. The review's helper refactor passes the
same focused units; the table measures the original equivalent fix.

Follow-up issues: #972 remains open for the earlier timing and RSS gap.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
