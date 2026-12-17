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

Follow-up issues: none
