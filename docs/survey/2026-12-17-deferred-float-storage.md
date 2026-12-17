# Deferred float storage during nested induction

A native float stored through the byte map used to ask camada for its
IEEE bits immediately. Bitwuzla encodes that operation with a function and
an assertion tying the bits back to the float. Even a store followed by a
load of the same type left that assertion in every later solver query.
The first incremental SMT dump for unsafe tanh contains 1,065 assertions,
574 mentioning that function directly. Deferring conversion leaves 25
assertions and no use of that function in the first query.

A tagged term retains the float and slice bounds through extraction and
reassembly. A surviving solver operation on the bits materializes the
conversion once for all slices. Camada journals the resulting tie across
solver pops. Direct bitcasts and constants retain their original bits.
The x87 explicit integer bit and sign operations keep their existing
handling. Model reads slice an existing representation without adding
a constraint after SAT. The float miter covers this with both single and
double precision and uses a partial read across a solver pop.

## Replays

The comparison uses 2b7401fe9 and the change on top, with sv-benchmarks
eb5dbd4c, width 32, round one, case 0 unsafe and case 1 safe, ILP32,
incremental BMC and unreach-call. Each mode ran the four pairs together
with a 60 second wall limit and 4 GiB address space limit. Cells give
verdict or failure, last base bound started, wall seconds and maximum
single-process RSS in MiB from GNU time. On a timeout the reported RSS may omit unfinished workers. Parallel RSS excludes the sum
of the workers. Timing is diagnostic under contention. The linkers
differed, so absolute memory also includes different startup costs.

| Mode | Input | Before | Deferred |
| --- | --- | --- | --- |
| Base | softsign unsafe | FALSE, 63, 56.72, 1531 | FALSE, 63, 2.71, 135 |
| Base | softsign safe | TRUE, 63, 39.47, 1038 | TRUE, 63, 2.02, 134 |
| Base | tanh unsafe | OOM, 63, 59.46, 3332 | timeout, 63, 60.11, 1194 |
| Base | tanh safe | OOM, 63, 59.52, 3334 | TRUE, 63, 19.47, 843 |
| Sequential | softsign unsafe | FALSE, 63, 38.04, 1537 | FALSE, 63, 3.50, 151 |
| Sequential | softsign safe | TRUE, 63, 23.73, 1050 | TRUE, 63, 3.40, 151 |
| Sequential | tanh unsafe | OOM, 63, 56.36, 3332 | timeout, 63, 60.16, 1196 |
| Sequential | tanh safe | OOM, 63, 56.96, 3332 | TRUE, 63, 26.83, 852 |
| Parallel | softsign unsafe | FALSE, 63, 53.58, 1515 | FALSE, 63, 1.80, 121 |
| Parallel | softsign safe | TRUE, 63, 36.05, 1020 | TRUE, 63, 1.82, 122 |
| Parallel | tanh unsafe | worker OOM + timeout, 63, 60.17, 1184 | timeout, 63, 60.17, 536 |
| Parallel | tanh safe | worker OOM + timeout, 63, 60.17, 1183 | TRUE, 63, 14.72, 782 |

All three softsign violation witnesses reached the assertion in native
replays of their 15 inputs. Both safe siblings proved true in each mode.
The sequential base reached bound 63 between retries at induction depth
one. The worker memory split, retry schedule and proof obligations are
unchanged. Unsafe tanh still needs an affordable exact assertion query at
bound 63. The timeout supplies no verdict.

Follow-up issues: #1821
