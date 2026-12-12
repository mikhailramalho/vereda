# Signed counter distance in the half_2 overflow proof

The ILP32 no-overflow task initializes `k = n` and `i = 0`, with only an upper bound of one million on `n`. The first loop subtracts one from `k` for every two added to `i`. The second subtracts one from `k` per unit increase in `j`. Its body already checks `k > 0` and aborts on failure. That check protects the second decrement on paths where it executes. The concrete program needs no lower bound on the input.

At bound one on bd20445e, the exact step query after the candidate retry is satisfiable with `n = -1`, `i = -2`, and `k = INT_MIN`. The equality `2*k + i = 2*n` holds modulo the word size, and `n - k = INT_MAX` satisfies the proposed signed distance range. The candidate comparing the counter with the limit is conditional on `0 <= n`. The abstract state can therefore take the first back edge and overflow on the decrement. From the actual initial state this input skips both loops.

The additional recurrence pass already pairs decreasing-accumulator distances with bounds from the increasing guard counter. It now also proposes that the wrapping distance of the guard counter from its start lies in the signed nonnegative range, independently of the sign of the limit. In half_2 this is `i >= 0`. It rules out a first-loop iteration for a negative input. For a nonnegative input, the checked range for `n - k` excludes `k = INT_MIN` under the input's upper bound. Initiation and preservation check the counter range alongside the existing claims.

## Measurements

The comparison covers all 98 YAML no-overflow properties on main at bd20445e and on 09d4356a2 with this change. Each run used the YAML data model, incremental BMC and k-induction. The 60-second wall limit included compilation. At most two benchmark verifiers ran concurrently. The two YAML files under nla-digbench/todo name a nonexistent relative property path, so their runs used the suite’s shared no-overflow.prp. Times reflect local load. TRUE means SUCCESSFUL and FALSE means FAILED. Timing sums include only tasks for which both binaries returned a definitive verdict, using the recorded wall times rounded to hundredths of a second.

| Suite | Tasks | Main TRUE | Main FALSE | Main TIMEOUT | Changed TRUE | Changed FALSE | Changed TIMEOUT | Both answered | Main seconds | Changed seconds |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| loop-invgen | 16 | 15 | 0 | 1 | 16 | 0 | 0 | 15 | 4.67 | 3.66 |
| loop-lit | 19 | 18 | 0 | 1 | 18 | 0 | 1 | 18 | 3.44 | 3.65 |
| loop-simple | 6 | 6 | 0 | 0 | 6 | 0 | 0 | 6 | 1.50 | 1.16 |
| nla-digbench | 57 | 12 | 22 | 23 | 13 | 23 | 21 | 34 | 63.97 | 73.71 |
| Total | 98 | 51 | 22 | 25 | 53 | 23 | 22 | 73 | 73.58 | 82.18 |

### Verdict changes

| Task | Main | Seconds | Changed | Seconds |
| --- | --- | ---: | --- | ---: |
| loop-invgen/half_2 | TIMEOUT | 60.00 | SUCCESSFUL | 0.26 |
| nla-digbench/ps3 | TIMEOUT | 60.00 | FAILED | 58.18 |
| nla-digbench/ps6-ll | TIMEOUT | 60.01 | SUCCESSFUL | 54.87 |

Both binaries returned FALSE for nla-digbench/todo/freire2, whose YAML expects TRUE. The changed binary reports an addition at line 34 in the base case at bound one. The trace starts with a very large negative double. Both `4*x` and `4*a` become negative infinity. Their difference is NaN, whose conversion to `int` has no defined C result. This trace does not establish a signed addition overflow on a defined execution. The mismatch precedes induction and is present on main. All other definitive verdicts agree with their YAML expectations. The main and changed binaries also differ in their base revisions. A single run near the wall limit cannot isolate the cause of a timing change.

Follow-up issues: #1615 remains open for progress proofs for half_2, apache-get-tag and heapsort, and reachable cycles for SpamAssassin-loop and string_concat-noarr. The no-overflow timeouts in loop-lit/gcnr2008 and nla-digbench still need diagnosis, as does the float-to-int conversion in the freire2 base-case report.
