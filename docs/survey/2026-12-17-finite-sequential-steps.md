# Finite loops in sequential induction

For #1616 the walker now executes short finite loops in the selected step
and its prefix. This keeps a pointer, the tag that selected it and later
updates together along each guarded path. The existing bounded-unroll
estimate limits the work, including child loops. The estimate alone never
establishes completion. A surviving back edge beyond the estimate refuses
the step. Each selected header visit checks its candidates and the selected
body and suffix run with property checking enabled. The base bounds stay
unchanged.

On 1ee3c4ce3 the new pointer grid test gave UNKNOWN on both data models
at k=1. With the change, both calls of the row checker are proved safe at
k=1. A second program compares independently chosen pointers at the last
inner visit. It stays UNKNOWN at k=1 and fails with a counterexample under
a maximum bound of five on ILP32.

## Dispatch measurements

I ran the four original .i files from sv-benchmarks eb5dbd4c217 with
`-m32 --incremental-bmc --k-induction --max-k-step 1` and unreach-call.
Both builds reported TRUE on all four. The zero-argument worker definitions
are incompatible with the one-argument dispatch type. Since #1666 the
guessed target set excludes those workers. These results give no evidence
that the worker protocols hold.

I repeated the comparison on copies giving thr1 and thr2 each one unused
`void *` argument. Both builds reached an inconclusive step on every copy.
The baseline already retries inner transitions, so the original construction
refusal no longer reproduces. The table gives verifier total seconds and
peak MB from one concurrent run of all eight jobs on CPUs 10–19. The
timings include contention and Lamport took longer with the change.

| Input | Main seconds | Changed seconds | Main MB | Changed MB |
| --- | ---: | ---: | ---: | ---: |
| cs_dekker | 5.687 | 4.216 | 196 | 111 |
| cs_dekker_unfair | 6.245 | 5.459 | 199 | 125 |
| cs_lamport | 7.678 | 11.925 | 220 | 220 |
| cs_szymanski | 6.395 | 6.157 | 194 | 127 |

The exact joint state survives finite dispatch loops. For an unbounded
worker the abstract header can still lose the relation to its entry round.

Follow-up issues: #2010.
