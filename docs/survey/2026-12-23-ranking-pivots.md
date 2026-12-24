# Distance to a fixed comparison operand in termination ranking

Part of #2247. A counter moving toward an unknown target can either increase
or decrease. Its absolute distance from that target can still decrease at
every step. Distance can also supply one component of a lexicographic rank
that allows another component to reset.

After ordinary synthesis fails, the existing comparison walk collects
ordered tests from the update expressions. For a comparison of two changing
coordinates it still proposes their minimum and maximum. For one changing
coordinate and a fixed pivot it now proposes the distance. The pivot must be
a constant or a term bound to a loop-invariant integer SSA operand. A fresh
nondeterministic choice made inside the loop cannot serve as a fixed target.

Use the comparison's signedness to order the two operands and subtract the
smaller from the larger. Even across the two signed extremes the result fits
in the original unsigned width. Recompute the observation after each actual
modular update. The synthesis engine can use either interpretation of its
bits, alone or in combinations. Its existing full continuing-edge and tie
checks remain responsible for strict progress. A failed proof leaves the
lasso search available. No evidence of nontermination follows from failure
to synthesize a rank.

## Paired measurements

Compared d17259f44 with this change, GCC 15 Release, Clang 23 frontend,
Bitwuzla, CPUs 30–39, four workers. Select each local SV-Benchmarks YAML
with a termination verdict in recursive, recursive-simple and the termination
families 15, bwb, crafted, crafted-lit, memory-alloca, nla, numeric,
recursive-malloc and restricted-15. Invoke the frontend with the YAML data
model and `--property termination --max-k-step 1`. No run reached the
external 10-second measurement deadline.

| 560 tasks | Main | With distances |
|---|---:|---:|
| Correct TRUE | 325 | 334 |
| Correct FALSE | 48 | 48 |
| UNKNOWN | 187 | 178 |
| Wrong | 0 | 0 |

All nine gains were UNKNOWN to TRUE and also reproduced at the other
pointer width. Repeat those nine in their own data models with the default
bound schedule, five workers, external 15-second deadline. Wall seconds
include the frontend on a shared machine. Main also proves GopanReps with
the default schedule, leaving eight additional results within this deadline.

| Input | Main default | With distances, seconds |
|---|---|---:|
| Addition01-2 | UNKNOWN at 384 | 0.49 |
| Addition02 | UNKNOWN at 384 | 0.62 |
| Addition03-1 | timeout | 0.63 |
| and-03 | timeout | 0.59 |
| CookSeeZuleger-TACAS2013-Fig8a | timeout | 0.24 |
| CookSeeZuleger-TACAS2013-Fig8a-modified | timeout | 1.20 |
| GopanReps-CAV2006-Fig1a | TRUE in 0.40 s | 0.40 |
| UrbanMine-ESOP2014-Fig3 | timeout | 0.54 |
| Urban-alloca-2 | timeout | 0.66 |

The stronger check can cost more than giving up at the first bound.
Fig8a-modified used 0.91 s of reported verifier time instead of 0.10 s
at that bound. Four afterrec controls showed simultaneous delays on the
first candidate launches. Repeating them in reverse build order took
0.31–0.39 wall seconds on the change and 0.33–0.45 on main.

## Validation

The 16 new runs cover two widths, signed and unsigned ordering, a fixed
stack cell, and a two-phase loop. Stutter, arbitrary reset, unsigned wrap
and changing targets all give FALSE_TERMINATION. An independent exhaustive
check of 4- and 8-bit signed and unsigned pairs agreed with mathematical
absolute distance and checked 131,040 non-equal unit steps toward the
target. CTest with `-R 'ranking|termination|lasso|recurrent|rank_|ranking_pivot'`
passed 1,378 with 174 skips and no failures.

Follow-up issues: #2247
