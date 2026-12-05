# Censored solver steps in growth fits

#969 investigates the growth table from [the SV-COMP run][run] at
25febe36. Replaying its 3158 ECA, Hardware and Combinations logs reproduces
the reported counts, but a missing solver duration was initialized to zero.
A limit after the solve starts therefore supplied a fictitious fitted
sample, sometimes satisfying the minimum sample count or bound span.

For example, Problem11_label46 reports solves of 0.001, 0.104, 8.039 and
31.905 s at bounds 1, 3, 5 and 7. Bound 9 starts solving and times out.
Only three completed points exceed the existing cumulative-time cutoff;
the missing bound-9 duration supplied the fourth point of its 4.64 fit.

The reader now retains an unknown duration until a timing is reported or
the log confirms a bound completed without a solver call. A measured zero
and an explicitly deferred query remain valid observations. Cumulative
fitting stops at the first unknown duration. No fitting threshold changes.

| Set | Old fits | Completed fits | Old supercubic | Completed supercubic |
|---|---|---|---|---|
| ECA | 500 | 419 | 77 | 51 |
| Hardware | 769 | 694 | 269 | 203 |
| Combinations | 96 | 64 | 37 | 34 |

The complete archive replay verifies that every other parsed statistics
field is unchanged. Growth classes also change in about 15 other sets:
Floats constant fits fall from 324 to 166, and some surviving fits become
steeper when a fictitious zero is removed. The three sets above are examples,
not the full impact. The regression fails on main and covers interrupted,
not-yet-started and partial timings, measured zero, deferred queries and
retaining a valid completed prefix. The three reader/configuration tests
pass, including the new unit without optional Python packages.

This corrects reporting; it changes no verifier query or solver policy.
Follow-up issues: #969 remains open for the valid solve-growth cases.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
