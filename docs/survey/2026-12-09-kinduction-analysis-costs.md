# What the k-induction analyses cost as programs grow

Issue #1246 lists six places where the analyses behind `--k-induction` do work
that grows faster than the program. None was measured. This entry measures each
on a generated probe, scaled by doubling, and fixes the three that showed. The
machine was loaded, so read the growth per doubling, not the absolute times.
Unless said otherwise a time is from the start of the binary to its first
"Checking bound" line, which is the candidate analyses plus loading the IR.

## Path equalities: fixed, was exponential

`expression()` in `path_equalities.cpp` walked a value's operands as a tree. A
loop body `a += b; b += a;` repeated k times uses every sum twice, so the tree
has about 2.6^k leaves. The first probe for the issue missed this because it
stopped at a small k.

| k | before | after |
|---:|---:|---:|
| 16 | 1.06 s | 0.03 s |
| 18 | 3.93 s | |
| 20 | 26.7 s | 0.03 s |
| 24 | over 100 s | |
| 160 | | 0.09 s |

The fix keeps, per path, the result of each instruction that has more than one
use. A value with one use is still interpreted directly, so a wide loop pays
nothing: a first version that kept every sum made the wide probe below a
quarter slower.

A second probe has n counters in one loop and nine branches (512 paths). There
the cost is the vector of n coefficients built for each of n counters on each
path: 0.22 s at 100 counters, 0.60 s at 200, 2.0 to 2.9 s at 400, the same
before and after. A sparse row would remove it. It is not changed here: a loop
needs hundreds of integer header phis to notice.

Issue #1211 does not overlap. Its cost is the solver's work on the equalities
in the inductive step of sumt7 to sumt9; the analysis proposes the same two
candidates there before and after this change, and takes no measurable time.

## Intervals: copies cut, still quadratic

The probe has n integer globals written in main under n branches and read in a
second function, so that the optimiser keeps them. Each block's state holds
every tracked global, and the pass kept a state for where each block starts and
one for where it ends. `perf` puts 88% of the run at n = 2000 under
`intervalCandidates`, nearly all in copying, comparing and freeing these maps.

| n | before | after |
|---:|---:|---:|
| 500 | 0.38 s, 152 MB | 0.32 s, 96 MB |
| 1000 | 1.45 s, 547 MB | 1.23 s, 295 MB |
| 2000 | 6.02 s, 1564 MB | 4.78 s, 808 MB |

Only a loop header's start state is ever read again, so the others are no
longer stored, and a block's end state is moved into place instead of copied.
That halves the memory and takes a fifth off the time. The growth stays at four
times per doubling: a state per block that lists every global is quadratic by
construction. Removing that needs states that share structure (a persistent
map, or per-block differences against the dominator), which is a redesign and
is left as a follow-up.

The linear `is_contained(globals, g)` scans did not reach 2% of the profile.

## Explicit-state search: stem copy removed, no cap added

Each step of the search copied the map of every value computed before the
loop. With 256 states and p values before the loop, the whole run took 0.67 s
at p = 3200 and 1.51 s at p = 12800; reading those values in place gives 0.46 s
and 0.72 s.

The state count itself is linear work, about 100 microseconds per state with
18 input classes: 4096 states 0.36 s, 16384 states 1.28 s, 65536 states 6.0 s,
262144 states 31 s. On that last probe k-induction alone answers in 0.15 s, so
the search can cost far more than what follows it. A cap is a policy with a
number in it, and it can turn a proof into UNKNOWN, so none is added here. For
scale: the two ECA tasks sampled (Problem02_label15, Problem03_label15) need 18
and 31 states.

## Not changed

Difference candidates. Every pair of header phis goes through `getMinusSCEV`:
0.27 s at 400 phis, 1.01 s at 800, 4.74 s at 1600, about 70% of it inside
ScalarEvolution. Bucketing phis by `backedge value - phi` would make it linear,
but it compares different SCEV expressions than the pairwise test does, and the
pairwise test also recurses through merge phis and selects. I could not show
that the two always agree, so the candidate set might change. Left as it is: at
100 phis the cost is below 0.1 s.

Dominator tree, loop info and ScalarEvolution built four times per function. On
one function of 48,000 blocks all the analyses together take 0.45 s and no
dominator or SCEV symbol reaches 2.5% of the profile.

Source invariants. `sourceInvariant` grows four times per doubling (4 ms for 50
proved candidates in one loop, 11 ms for 100, 47 ms for 200, 199 ms for 400),
but the run at 400 takes 16 s, so it is about 1% of it.

Witness reachability. One `checkSatAssuming` per proved candidate cost 12 ms in
total for 400 candidates. Behind a base case that takes the solver 3.2 s
(factoring a 32-bit product) each check still took 0.5 ms, because the solver
has just answered the same question.

## Checks

The candidates printed, the verdicts and the explicit-state lines are the same
before and after on the 526 runs of the tests matching
`kinduction|explicit_state|interval` (644 candidate lines). The new test
`kinduction_shared_sums_safe.c` has k = 24: it timed out before and takes
0.2 s now.

Follow-up issues: intervals keep one full state per block, so time and memory
stay quadratic in blocks times tracked globals (808 MB at 2000 by 6000), and
need states that share structure; a cap on the explicit-state search's states
(2^18 states take 31 s where k-induction takes 0.15 s) is a decision for the
maintainer; path-equality rows are dense, n coefficients per counter per path;
difference candidates test every pair of header phis; a chain of 16,000
`if (nondet()) g = i;` statements on globals the optimiser removes takes 34 s,
four times per doubling, with or without `--k-induction`, and was not
attributed.
