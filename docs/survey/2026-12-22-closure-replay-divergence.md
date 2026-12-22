# Leave divergent finite-state replay at the first mismatched edge

Finite state closure records a possible route to an error. Integer
replay already checked input call sites, but the walk could follow the
wrong conditional successor and run until it needed another input.
Widening and independent choices for fresh inputs can both produce
such a route.

## Save the active route

An initial version put branch choices in the same log as the input
restrictions. That charged discarded paths against the input budget.
On Problem06_label27 the candidate disappeared and a verified failure
became a timeout. That version was discarded.

Exploration is depth first. Each pending state stores its position in
the active route and, for a conditional or switch fork, the successor
to take when resumed. Restricting the snapshot still happens before
queuing it. Only the local PHI transfer waits until resumption. A fork
for a numeric region resumes at the original instruction. Popping a
state truncates the route to its shared prefix. The proof keys,
restrictions, exploration order and input budget are unchanged.

A recorded choice is a terminator and successor block, so switch
labels sharing a destination agree. The route has its own copy of the
existing saved-fact budget. If full, leave the old input-only replay
available. No partial route is used for matching.

## Private replay only

The walker ignores folded-false arrivals. For a unique live
conditional or switch successor it checks the next route entry before
interpreting the destination. A different source, destination or extra
edge abandons the private walk. When several successors are live,
the walk can visit multiple paths and a linear sequence cannot tell
which of them is wrong. Stop comparing edges and keep the original
input replay in that case. No symbolic path is constrained and an
error still needs the normal solver and witness path.

## Measurements

Main d63da10a8 and 5a10f4dcb used Release LLVM 23.1.6 builds, the
unreach-call wrapper for ILP32, incremental BMC and k-induction, query
tracing, two logical CPUs per job, 6 GiB of address space and a 60-second
wall limit. Four tasks ran at once on each build. The sample is the ten
eca-rers2012 and ten combinations inputs from the gap profile.

Both builds found six correct failures and timed out on four inputs in
each family. All 12 witness input sequences matched. Compiling the
programs with GCC -m32 -O0 -fwrapv and replaying the extracted inputs
under qemu-i386 reached the assertion in reach_error after exactly the
expected number of calls (8 to 136) on every one.

| Family | Main total wall (s) | Patch total wall (s) |
|---|---:|---:|
| eca-rers2012 | 310.29 | 290.29 |
| combinations | 331.67 | 315.93 |

Two timeouts never tried private replay. All six unsuccessful attempts
detected a mismatch and returned to ordinary verification. Summed
private walk times fell from 1.055 to 0.515 seconds. Machine load
varied enough that the overall wall difference cannot be attributed to
this patch. For example, Problem15_label37 fell from 369 to 15 ms in
that sample but three interleaved measurements per build gave medians
of 16 and 15 ms.

## Controls

A separate program compared two fresh inputs and ran 1,024 iterations
of an integer recurrence on either arm. Only the unequal arm reached
the error. The candidate supplied two zeros. Across three interleaved
runs per build the median private walk time fell from 11 ms to below
1 ms. Ordinary verification found the error on every run.

The regression suite covers a divergent conditional, a switch taking
the wrong destination, two live arms and a matching 257-input route
with shared switch destinations. All 34 focused registrations passed.
The broader selection of 1,764 tests had 11 skips and no failures.
## Symbolic forks

CI found a regression in chain_order_unlimited@run2. Fixing integer
inputs leaves global addresses symbolic. The first comparison in pad
therefore had two live successors. Discarding the replay there forced
several ordinary bounds and repeated layout solves. The private replay
can already check all feasible layouts at its recorded bound.

Three interleaved tests/run.py runs per build with the ILP32 property
file and k-induction yielded these medians. Each found the error.

| Build | Wall (s) | Solve (s) | Peak (MiB) |
|---|---:|---:|---:|
| CI base 3ac63565c | 1.22 | 0.77 | 130 |
| 5a10f4dcb | 5.58 | 2.00 | 295 |
| Keep replay on symbolic forks | 1.32 | 0.93 | 130 |

All 38 state and chain controls passed. The repeated 20-task sample
retained all 12 identical witnesses, verified independently as above,
and the same eight timeouts. The six unsuccessful attempts still
detected a divergence.

Follow-up issues: none.
