# Exhaustive input partitions at heap joins

The leak replay from #2458 already collects integer inputs that become
constant on individual arms of a heap join. A symbolic leak check can
still require reads through many possible pointers after those arms merge.

Record a singleton as covered only when its private walk consumed the
input and discharged every property and unwinding check. Group values by
entry call site. If at least two distinct covered values form one contiguous
unsigned interval, run one more walk with the input outside that interval.
The unsigned comparison `hi - lo < v - lo` includes the values below
`lo` by modular subtraction. Only the entry activation at that site is
restricted. All other inputs remain symbolic.

A violation goes through the ordinary reporting path. The remainder
can close the proof only if it also discharges every check. If only bound
cuts remain, the base can advance without transferring any private candidate
evidence to induction. A gap, unsupported operation or unresolved property
leaves the original symbolic query available. No threshold on the input
domain or time spent solving is needed.

## Measurements

Compared with 5a5530ca6 on the uthash timeouts in run 51510907550,
using the ILP32 wrapper with incremental BMC and k-induction. Each
property has 18 rows covering BER, FNV, JEN, OAT, SAX and SFH on
test2-2, test3-2 and test4-3. These programs admit counts through
9999 or 10000. Measurements used CPUs 10–19 with concurrent jobs.
Wall times include the wrapper and depend on machine load.

First, replace the input at source with each of 0 through 5. All 216
standalone main runs proved safe. The 108 memsafety runs took 109.6 s
in aggregate with 1.93 s of reported walking and 0.16 s of solving.
The cleanup runs took 86.8 s with 0.95 s walking and 0.15 s solving.
The symbolic remainder above 5 timed out on all 36 rows at 30 s.
Dropping this remainder would leave most of the domain unchecked.

On the original inputs both builds timed out on all 36 rows at 30 s.
Median completed bound and reported peak memory moved together as
the search reached deeper bounds.

| Property | Main k | Partitioned k | Main MB | Partitioned MB |
| --- | ---: | ---: | ---: | ---: |
| valid-memsafety | 1 | 11 | 109 | 381 |
| valid-memcleanup | 1 | 13 | 100 | 173 |

With an early return for inputs above 5, all 36 partitioned runs proved
safe in 1.3–11.3 s. The six BER controls tested on main timed out at
25 s. On 18 unmodified negative controls covering test3-1 under both
properties and test4-2 under memsafety, both builds found all violations
at bound 3. Total wall time went from 84.7 to 25.7 s. Median time for
test3-1 under memsafety fell from 11.0 to 1.7 s. The test4-2 cases never
entered the residual walk and took a median 0.87 and 0.89 s in three
repeats per case under lower load.

The remaining challenge is to cover long symbolic tails without repeating
work at successive bounds. This experiment applies only to leak checks.

Follow-up issues: #2655
