# Compare SC ranks when both thread ids are known

In run 50117732783 the heap forwarding test took 0.53 s on main
and 3.17 s with tagged clocks. Its walk grew from 0.39 to 3.04 s,
including the solver query for admission of shared storage. The final
solve stayed at 0.04 s.

For event clocks with known thread ids, strict order is exactly rank
order, admitting equality only when the left id is smaller. Use this
narrower comparison for edges, atomic regions and candidate precedence.
A symbolic source can come from any thread and retains the full comparison.
An equal-rank test checks both directions with an initial value and a write.

Directly requiring the absence of preceding writes for the initial value
also reduced the forwarding time, but three symbolic alias controls timed
out. Adding precedence to the source disjunction and filtering candidates
on guarded creation edges both slowed down forwarding. None of these
changes is included.

In a paired run against 63472c774 the forwarding test took 1.20 and
1.16 s respectively, peaking at 101 MB in both versions. All five
verdicts matched. The four local alias controls took the following wall
seconds. The false cases slowed down, especially on ILP32. The benchmark
reported no regressions in this run.

| Alias case | Main | Rank comparison |
| --- | ---: | ---: |
| False ILP32 | 0.70 | 2.61 |
| False LP64 | 1.99 | 3.22 |
| Safe ILP32 | 0.94 | 0.95 |
| Safe LP64 | 2.19 | 1.87 |

The seven examples in the thread tag survey retained their verdicts
with a 180 second limit. This run overlapped the regression suite.
The slowest, mix001.oepc, took 103.34 seconds, exceeding the earlier
90 second budget.

## Heap forwarding profile

Time each walker call to checkSatAssuming and count calls in five serial
rounds of the heap forwarding test. Run base, current, first tagged,
release only, plain heap ranks and tie-aware heap ranks in that order,
reversing it on alternate rounds. Each row gives median seconds. The
query is part of walk time. Wall time includes the front end.

| Version | Queries per walk | Query | Walk | Final solve | Wall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Base 63472c774 | 1 | 0.863 | 0.875 | 0.090 | 1.208 |
| First tagged fac4ebae7 | 1 | 6.706 | 6.716 | 0.084 | 7.016 |
| Restore release disequalities only | 1 | 6.641 | 6.652 | 0.084 | 6.914 |
| Plain heap ranks with distinctness | 1 | 0.954 | 0.964 | 0.013 | 1.208 |
| Tie-aware heap ranks | 1 | 7.103 | 7.114 | 0.087 | 7.417 |
| Current 674f7f001 | 1 | 0.854 | 0.865 | 0.076 | 1.107 |

All 30 runs found the expected assertion failure. The single query in
finishThreads checks invalid storage and synchronization before admitting
the execution. It explains nearly all of the walk slowdown. There was
one allocation, ten memory admissions and zero releases. Restoring the
guarded threadRequire inside released therefore emitted no constraints.

Each experimental row changes only fac4ebae7. For plain heap ranks,
keep tagged SC clocks and omit the release disequalities. In comparisons
of allocation against release, release against use, and allocation against
access, extract bits 63 through 2 of each clock, dropping the two thread
bits. Use unsigned strict order on those ranks. Require unequal ranks for
every such pair of distinct instruction clocks, even when disabled, to
avoid disagreeing with tagged order on a tie. Every interleaving has a
representation with unique ranks. The tie-aware heap variant instead
admits equal ranks exactly when the first id is lower, without adding
any rank disequalities.

Only the plain heap experiment with extra constraints recovered the
time among these alternatives. This does not isolate the cost of
concatenation from the effect of ruling out rank ties. Keep 674f7f001,
which recovers the time by resolving ties for known event comparisons
in the SC encoder while leaving heap comparisons alone. The fixture
generated 336 pairwise conflict constraints on the base and zero on
the tagged versions, with 408 source choices and 360 bounds throughout.

## Paired sample

Repeat the seven ILP32 unreach-call tasks at unwind three with a
240 second limit. Run one pair per task in parallel, switching which
version goes first on successive tasks. Each pair runs serially.
The table gives wall seconds, including the front end, for one run
per version. Count generated terms before simplification.

| Task | Base | Current | Base pairs | Current pairs | Choices | Bounds |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Goblint 13-privatized 52 | 0.31 | 0.31 | 0 | 0 | 0 | 0 |
| mix001.oepc | 80.69 | 62.77 | 705 | 0 | 1015 | 781 |
| mix001.opt | 41.64 | 44.75 | 390 | 0 | 652 | 465 |
| mix002.oepc | 69.77 | 49.96 | 438 | 0 | 639 | 463 |
| mix002.opt | 54.07 | 50.25 | 390 | 0 | 650 | 464 |
| mix003.oepc | 50.65 | 34.74 | 437 | 0 | 637 | 462 |
| mix003_power.opt_pso.opt_rmo.opt_tso.opt | 44.76 | 52.26 | 389 | 0 | 648 | 463 |

All six mix tasks produced the expected failures. Goblint 52 remained
unknown with incomplete finite coverage. The 2,749 pairwise conflict
constraints disappeared. Source choices and bounds stayed unchanged.
Four mix runs were faster. The optimized variants of mix001 and mix003
were slower. These single pairs do not establish a uniform speedup.

Follow-up issues: none
