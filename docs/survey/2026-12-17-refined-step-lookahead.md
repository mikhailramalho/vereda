# Give the reachable prefix one bound before repeating division refinement

Issue #1511 reports a lost counterexample after #1414. I built 0bd3122b5
and restored the only changed production file, intervals.cpp, from its
parent af68e4fe1 for comparison. The runs used ILP32, unreach-call,
incremental k-induction, verbose logging and `--dump-smt-too` to measure the
queries actually solved. Pairs below are parent / #1414. Times are verifier
wall seconds on a shared machine. A dash means the solve was still running
at the 60 CPU second limit.

| Problem, k | Base bytes each | Base walk | Base solve | Step bytes each | Step walk | Step solve |
|---|---:|---:|---:|---:|---:|---:|
| 11 label31, 1 | 1644 | .006 / .003 | .004 / .002 | 288722 | .343 / .157 | 4.129 / 3.583 |
| 11 label31, 3 | 199179 | .265 / .267 | .108 / .107 | 860758 | .384 / .377 | — / — |
| 18 label59, 1 | 1644 | .011 / .008 | .002 / .002 | 1002391 | 1.095 / .722 | — / — |

The base dumps are byte-identical. The step dumps differ on 2, 4 and 2
lines respectively and match after masking binary constants. Step check
counts stay at 6, 6 and 5. The tighter bounds change the solver search.
Neither historical build answered within the local limit, so these runs
do not reproduce the timing gap on the benchmark host.

## What changed since #1414

The literal domains added in #1764 already propose the tighter range with
either policy. On Problem11_label31 local widening proposes both
`a25 in [7, INT_MAX]` and `[9,14)`. Main proposes only the latter.
On Problem18_label59 the corresponding ranges for a18 are [7, INT_MAX]
and [8,13). Disabling cell thresholds adds one check to each step.
This also explains why reverting the change would no longer recover the
old solver input.

For this comparison I returned an empty threshold list from
`Program::cell` in a control build of 1ae21e21d. Pairs are function-local
thresholds / main with the same run options as above.

| Problem, k | Base bytes each | Base walk | Base solve | Step bytes | Step walk | Step solve |
|---|---:|---:|---:|---:|---:|---:|
| 11 label31, 1 | 1644 | .004 / .004 | .001 / .002 | 336691 / 335127 | .164 / .172 | 11.156 / 15.226 |
| 11 label31, 3 | 196583 | .290 / .282 | .095 / .096 | 934317 / 929931 | .351 / .335 | — / — |
| 18 label59, 1 | 1644 | .010 / .011 | .001 / .001 | 1117343 / 1115821 | 1.001 / .989 | — / — |

Dropping the weaker interval when a literal domain implies it also timed
out on both tasks. I kept all candidate generation and checks unchanged.

## Choice of work order

After a settled inconclusive unreach-call step that refined abstract
integer divisions with exact equations, extending the same step repeats
that arithmetic over a longer arbitrary prefix. Let the existing cooperative
base callback try one more configured bound first. On Problem11_label31
the first step takes 13.709 s, the base at 3 solves in .103 s and the
base at 5 finds the error in 13.142 s. The step at 3 never needs to run.

An open prefix still returns to the pending induction depth. The next
round reuses the already checked base. The callback respects the bound
limit and declines in the parallel step worker or after an incomplete
base. No time measurement, unchecked candidate or abstract model supplies
a verdict. This can spend an extra base solve before a successful proof.
It cannot speed up a proof blocked on the first step, including
Problem18_label59.

## Paired sample

The original 27-task manifest was unavailable. The local sample uses all
nine names in #1511 plus 18 from the two earlier interval surveys. Problem
numbers and labels follow.

| Problem | Labels |
|---|---|
| 10 | 00 08 12 16 24 32 40 48 |
| 11 | 04 07 12 17 20 31 34 36 44 |
| 12 | 16 47 53 56 |
| 16 | 19 45 |
| 18 | 02 26 40 59 |

One reported run per build on the shared development machine, CPUs 10–19, Release,
Bitwuzla, same options without dumps, 60 CPU seconds per verifier. All
130 minepump spec3 and spec5 tasks cover the 32 in the issue. Both builds
gave 81 true and 49 false, all matching the property metadata.

With lookahead the 27 ECA tasks gave 6 true, 7 false and 14 timeouts.
Main gave 6 true, 4 false and 17 timeouts. No definite answer changed or
was lost. These are the changed answers and the three other counterexamples
that used lookahead, in CPU seconds including compilation.

| Problem | Main | Lookahead |
|---|---:|---:|
| 11 label31 | timeout | 27.46 |
| 11 label34 | timeout | 34.73 |
| 11 label20 | timeout | 30.07 |
| 10 label48 | 26.52 | 4.28 |
| 10 label12 | 33.75 | 6.40 |
| 10 label24 | 28.82 | 4.49 |

Follow-up issues: #1417 tracks first-step solver cost under tighter ranges.
