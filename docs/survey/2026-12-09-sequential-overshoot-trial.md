# A flat-loop overshoot candidate trial (#1201)

At main 41b61334, ILP32 `loop-invgen/half_2.i` and
`loops-crafted-1/vnew1.c` remain UNKNOWN under unreach-call k-induction
through bound four. Their suffix steps admit counters past the first
loop's exit. The existing recurrence-bound producer is used only when
refining an inner loop, so neither task receives its overshoot proposal.

A trial reused that producer on the existing inconclusive-step retry,
for every reachable function. It built the loop analyses once per
function. The entry and preservation obligations were unchanged.

| Task | Main, bound four | Trial |
|---|---|---|
| half_2 | UNKNOWN | UNKNOWN |
| vnew1 | UNKNOWN | 25-second CPU limit during the retry's first step |

The limits were 25 CPU seconds, 30 wall seconds and 6 GiB per run. These
are bounded local probes, not performance measurements. No gain was
established, so the trial is not adopted; production code is unchanged.

For half_2, the exact step still permits n=5, i=6 and k=-2147483646.
It satisfies the proposed i-n<=1 bound and the existing modular relation
2*k+i=2*n, but violates k>0. A separate solver confirms this fixed state
is SAT. Thus the counter's overshoot bound alone does not exclude the
accumulator's signed alias. Negative n also permits zero loop iterations,
so an unconditional nonnegative accumulator proposal would be wrong.

For vnew1, the exact step with the overshoot bound is UNSAT in an
independent solver. Its division abstraction is still SAT: n=0, i=0,
k=0 and the abstract value of n/3 equal to one. The default solver did
not finish that abstract retry within the CPU limit. Removing the
redundant lower-counter bound leaves the exact query UNSAT too.

The patch and queries are retained as an unadopted experiment. No broad
suite, corpus comparison or speedup claim follows from these probes.
Remaining work stays in #1201.

Follow-up issues: #1270 (conditional accumulator ranges), #1271 (quotient
abstraction before the expensive abstract solve).
