# Constrain the first symbolic-size witness query

On main ebbd4b6d with LLVM 23.1.6 and camada 0.27, three solver-entering calls
to single() dominate the walk of 32_floppy. Their guards are feasible and each
size has several possible values. The three size terms are distinct. In the
instrumented default-check run, feasibility queries took 38.40, 12.01 and 3.91
seconds; uniqueness queries took another 8.15 seconds. This fixture does not
demonstrate a benefit from caching guesses.

The first query now asks whether guard and size != candidate is feasible. The
candidate is zero. A SAT answer also caches the guard as feasible at the
current constraint epoch. SAT supplies the model for the existing uniqueness
query. UNSAT proves that size equals the candidate wherever the guard holds.
The walker then checks feasibility to preserve infeasible-path pruning from
#791. Each accepted candidate is proved on its own path. Each solver-entering
call still needs at most two solver queries. Constant, range-singleton and
known-infeasible shortcuts still apply.

## Measurements

All measurements use this machine's assigned CPUs 20-39 and 60-79. Two
repetitions alternate build order and swap CPUs 37 and 38. Floppy uses its
imported RUN flags; uthash uses unlimited k steps. Wall seconds and reported
peak MB are listed in matching run order.

| Fixture | Main wall s | Change wall s | Main MB | Change MB |
| --- | ---: | ---: | ---: | ---: |
| esbmc/32_floppy, pair 1 | 87.70 | 68.78 | 1493 | 1256 |
| esbmc/32_floppy, pair 2 | 74.48 | 67.88 | 1486 | 1261 |
| uthash_SFH_test9-2.i, pair 1 | 85.49 | 83.18 | 548 | 523 |
| uthash_SFH_test9-2.i, pair 2 | 97.90 | 82.49 | 517 | 516 |

Both floppy runs report FAILED and both uthash runs report SUCCESSFUL with
either build. In these local observations, floppy's median wall time falls
from 81.09 to 68.33 seconds. Its walk times fall from 40.50/35.58 to
29.78/29.64 seconds. The final solve improves as well. The timings vary
between repetitions. These loaded-machine observations do not establish a
stable gain. CI bench validation is required. The measurements below precede
removal of the unhelpful candidate cache and the addition of SAT feasibility
caching; they describe the first revision.

The paired 17-task ReachSafety screen retains every expected verdict. Combined
CPU falls from 1731.55 to 1716.64 seconds. The largest per-task increase is
4.9% on softmax_7; the largest decrease is 9.7% on Fermat. Fermat's peak
memory rises 6%. A separate softmax_7 confirmation takes 104.11 seconds on
main and 103.10 with the change, with 389 and 398 MB peak memory respectively.
An additional LP64 Fermat comparison takes 133.03 and 122.82 seconds, with 800
and 780 MB. The official 17-task Fermat run above uses ILP32.

The existing Vereda suite passes 1516 configurations, with one existing skip.
The new repeated-size test passes on ILP32 and LP64. A sample of 934 imported
configurations also has zero failures. The new test checks that each memory
operation can use either allowed symbolic size. Existing #791 tests retain
their checks that infeasible size queries stop the path immediately.

## Rejected alternatives

Skipping size queries altogether shortens the default-check walk to 8.01
seconds, but times out at 200 seconds against 159.24 seconds for main. The
final solve benefits from the state those queries establish. Trying size ==
candidate before the normal query adds a third query when the guess is
impossible; its imported screen took 136.23 seconds. An early uniqueness proof
without feasibility pruning passed uthash but failed seven #791
configurations. Retaining feasibility checks in that case avoids the extra
walking and passes those regressions.

This change addresses part of #827 by changing how the initial witness is
found. Every accepted size retains its solver proof.

## Independent CI validation

The CI bench for revision 0221f3b4 against ebbd4b6d reports no regressions
across its 14 selected fixtures. With the imported RUN flags, 32_floppy
retains FAILED and improves from 36.16 to 30.13 seconds wall time, from
16.09 to 13.16 seconds walk time, and from 18.92 to 15.88 seconds solving.
Peak memory falls from 1510 to 1257 MB. This independently supports the
floppy gain after removing the value cache; it does not establish an
uthash gain. The changes and full regression jobs also pass.

Validation: [Tests run 47266015932][ci].

[ci]: https://github.com/mikhailramalho/vereda/actions/runs/47266015932
