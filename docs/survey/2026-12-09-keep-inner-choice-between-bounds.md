# Keeping the inner-loop choice between bounds of the inductive step

Issue #1240 proposed keeping `abstractInner` and `candidateInner` per step
header between bounds, so that a bound starts from the transitions the last
one chose instead of finding the same reachable cuts again. It was measured
and is not adopted: under the rule that no proof may be lost, it costs more
than it saves on every program tried. No code changed.

## Why it would be sound, and why it needs a retry

2026-12-08-induction-inner-transitions.md replaces an inner loop only after
its cut is reported reachable and the ordinary checks are UNSAT. That order
is a choice for precision. The soundness argument there never uses the cut:
a transition starts at an arbitrary header, havocs every prior write and
follows every exit, so it overapproximates the loop at any bound, and the
checked prefix and the k hypotheses are built the same way. A step that
holds with transitions kept from an earlier bound is therefore a proof.

Precision is the other direction. A loop cut at bound k may unwind fully at
a larger bound, where checked unrolling is exact and the transition is not;
candidates dropped under a kept transition might have survived unrolling.
So a kept attempt that is inconclusive must be followed by today's sequence
from empty vectors and from the candidates the bound started with. With that
retry each bound either proves or ends in exactly today's state, so every
proof found today is still found. Both variants below were built that way.

## What was measured

The probe is an outer `while (nondet)` loop with three inner loops of 100
iterations and a chain of D+1 variables shifted once per iteration, whose
assertion on the first needs D+1 hypotheses. Runs used `--k-induction
--property unreach-call --no-summarize-array-loops`, CPUs 41-43, a loaded
machine. Bounds go 1, 2, 4, 8, 16, 32.

Main walks the step 7 times at every inconclusive bound (1 unrolled, 3 cut
retries, 3 refinements) and 4 times at the proving one, as the issue says.
But the walks that find the cuts are the cheap ones: the first reachable cut
stops everything behind it. At k = 32 the three take 9, 19 and 19 ms to walk
and 3 to 4 ms each to solve; at k = 16, 3, 7 and 7 ms. The whole D = 30 run
takes 0.6 s.

Variant 1 keeps both vectors. Variant 2 keeps only the transitions and
refines again. Proof at bound 32 (D = 30), and no proof up to bound 40
(D = 60):

| | step walks per inconclusive bound | D = 30 step walk + solve | D = 30 wall | D = 60 wall |
|---|---|---|---|---|
| main | 7 | 0.22 + 0.21 s | 0.61 s | 1.35 s |
| variant 1 | 8 | 0.23 + 1.14 s | 1.56 s | 1.71 s |
| variant 2 | more (it refines twice) | 0.30 + 0.36 s | 0.88 s | 2.30 s |

The kept attempt is inconclusive at every bound but the last, and then the
bound pays for it and for all of today's walks. At the proving bound variant
1 walks once instead of 4 times, but its query carries the header candidates
of the kept refinement and takes 0.89 s to solve where main's takes under a
millisecond.

All 165 `tests/vereda/kinduction*.c` programs, first RUN line, main against
variant 1: no verdict changed (68 FAILED, 60 SUCCESSFUL, 36 UNKNOWN). 44 of
them retry on a reachable cut. Cut retries stayed at 133: the kept attempt
never proved a step, in 96 tries. Step walks went from 582 to 678, step walk
time from 1.15 to 1.47 s and step solve time from 20.5 to 25.6 s.

A cheaper exact retry was looked for and not found. Whether today's sequence
would prove the bound is only known after its unrolled walk, and each walk
with part of the transitions can itself prove, so none can be skipped.

Follow-up issues: with `--witness` (which `--property-file` turns on) and
`--k-induction`, the probe for I = 3, D = 6 aborts in most runs through the front end
with Bitwuzla's "Dereferencing null sort handle" or "null expression
handle" while the base walk resumes at bound 2 or later. The backtrace ends
in `Terms::lor` called from `Walk::loop` at walker.cpp:2058, the
`reachedHeaders` update. It is on main (c840826a) and not related to this
issue.
