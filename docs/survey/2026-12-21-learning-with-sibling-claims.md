# Learning alongside other claims at the same bound

[PR #2350's bench](https://github.com/mikhailramalho/vereda/actions/runs/50893041145/job/157106150699)
reported a regression on `esbmc/11_cars`. Walk time stayed at 0.01 s,
solve time grew from 10.07 to 12.18 s, and wall time grew from 10.16
to 12.26 s. Both versions verified the program successfully.

The program checks nine assertions. Learning a relation after one
ordinary check changes the solver's state for the remaining checks at
the same bound. Count distinct program claim groups before reducing any
phase to a subset for rechecking. Retain a new ordinary lemma only for a
single group. Multiple checks with the same violation term still share a
group. Splitting paths and learning the existing split lemma are unchanged.

## Measurements

Run `./vereda --bin <binary> --clang <clang-23> tests/esbmc/11_cars.c`
under `perf stat -e instructions:u`. Counts include the front end.
I ran the packed binaries from the base, PR and latest main workflows
on CPUs 31–33, then a release build of the fix on CPU 34. The host was
busy and these runs used different CPUs, so use instructions to compare
solver work. All four reported SUCCESSFUL.

| Binary | Billion user instructions |
| --- | ---: |
| Base 90b5b1b67, run 50892620902 | 73.308 |
| PR merge f2a17a59, run 50893041145 | 90.093 |
| Main 4a847bcdf, run 50895494511 | 73.310 |
| Fix on 4a847bcdf | 73.296 |

The same effect was present without the intervening merges. Alternating
local builds on CPU 30 gave 73.295 billion on 6de852621 versus 90.086
billion on c9f734a, averaging two runs apiece.

I reran the four original prefixes and their four finite variants from
[the selective learning survey](2026-12-21-selective-claim-learning.md)
on CPU 35. All eight kept their verdicts. The original prefixes used
4.700, 4.041, 5.395 and 1.914 billion instructions in the survey's
order. The finite trex03 proof took 44.595 billion instructions,
compared with 44.596 billion before this change. The previous gain
on that completed proof remains.

Follow-up issues: none
