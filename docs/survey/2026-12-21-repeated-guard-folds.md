# Repeated guard folds during k-induction

On `tests/vereda/kinduction_nested_bounded_early_false.c`, a release
`perf record -F 997 -e cycles:u` profile of `c5bdd0a9f` attributed 14.2%
of samples to `Terms::conjunct`, 10.5% to `assumed` and 5.3% to `shapes`.
An instrumented run counted 770,860 ordered pairs already interned among
the first 800,000 `land` calls reaching the final guard check. By that
point `conjunct` had examined 34.2 million literals. In 5.91 million
`assumed` calls 2.68 million ran out of budget after a memo miss.

A conjunction with another conjunction on the left can be expensive to
reconstruct. Only `land` interns an And, after checking both operands.
Reuse that exact ordered pair before scanning its guard again. Leave
first-time folds, contradictions, and the 64-literal search bound alone.
At the assumption budget cutoff an operand can only reuse an existing
memo entry or stay unchanged. Look it up without another recursive call.
For a cached range shape skip the worklist but still intersect the answer
with the current fact. All three changes reuse existing tables.

## Comparison

Built release binaries and both widths of the C models. Ran
`./vereda.py --bin <binary> --clang <clang-23> -m64 --k-induction
--max-k-step 301 --no-summarize-array-loops
tests/vereda/kinduction_nested_bounded_early_false.c`, also with `-m32`.
Wall time and retired user instructions include the front end.

On CPU 30, four runs per binary at 64 bits compared main (A), just the
ordered And lookup (B), and all three changes (C), in order ABCCBAACBBCA.

| Binary | Median wall (s) | Median instructions (billions) | Peak RSS (MiB) |
| --- | ---: | ---: | ---: |
| A | 2.75 | 10.095 | 242.8 |
| B | 2.30 | 7.665 | 242.8 |
| C | 2.46 | 7.496 | 242.8 |

The guard lookup accounts for most of the improvement. The remaining
two changes saved a further 2.2% of instructions together. The wall
measurements do not establish a separate speedup for those two changes.

Repeated on CPU 32 after the regression tests in order ACCA per width.
These are the two-run means.

| Width | Wall (s) A → C | Task clock (s) A → C | Instructions (billions) A → C |
| --- | ---: | ---: | ---: |
| 32 | 2.70 → 2.25 | 2.675 → 2.219 | 10.091 → 7.483 |
| 64 | 2.80 → 2.45 | 2.704 → 2.419 | 10.121 → 7.490 |

The host was shared. Two earlier ACCA batches on CPU 30 during other
work had 64-bit wall times between 2.90 and 7.92 s, with a median of
3.51 s on A and 4.17 s on C. Instructions were more consistent at
10.08 and 7.49 billion. All runs retained the same failure on line 15
at outer iteration 0 and inner iteration 99. With `--dump-smt-only`
at 64 bits all 19 SMT queries matched byte for byte from `(set-logic`
through `(exit)` between A and C.

## Controls

CPU 31, order ACCA, each Vereda test's 64-bit RUN flags and default
flags for `esbmc-unix2/27_exStbFb`. The table shows two-run means.
The four safe tests remained successful and the imported test still failed.

| Input | Wall (s) A → C | Instructions (millions) A → C |
| --- | ---: | ---: |
| kinduction_nested_bounded_safe | 0.30 → 0.30 | 338.7 → 338.7 |
| range_walk_budget_safe | 0.25 → 0.26 | 261.9 → 261.9 |
| affine_hull_scalar_safe | 3.61 → 3.51 | 8356.0 → 8355.8 |
| 27_exStbFb | 2.25 → 2.45 | 6772.8 → 6772.9 |
| difference_symbolic_safe | 2.25 → 2.00 | 6012.8 → 6012.7 |

A new conjunction can pay for a missed lookup. To exercise growing
guards, loop 3,500 times with a fresh nondeterministic early return
on every iteration, then assert a nondeterministic integer. With
`-m64 --unwind 3501 --no-summarize-array-loops --dump-smt-only`
the same comparison used 576.2 → 576.6 million instructions and
0.40 → 0.45 s wall. This sample does not bound overhead for other inputs.

Follow-up issues: none
