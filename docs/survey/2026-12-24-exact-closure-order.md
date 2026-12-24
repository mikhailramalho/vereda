# Explore new guard regions first during exact loop closure

## What delayed the counterexamples

Nightly run 51510907550 timed out on 172 eca-rers2012 inputs expecting
a violation. Of those, 124 also appeared on the comparison list of bugs
other tools found. The 24 from Problem07 had stopped logging during
compilation. The other 100, from Problems 11–19, all tried replay before
resuming induction.

On main d6fd4200b, which includes #2602 and #2603, I profiled one missed
input from each of those eight problem families. Numeric widening found
an abstract path to the error. The exact retry followed a long sequence
of arithmetic updates before returning to the other inputs. It stopped
at 2,049 pending alternatives on Problems 11, 12, 13 and 17, and 4,097
distinct exact keys on 15, 16, 18 and 19. Without a better proposal the
walker tried the abstract inputs, diverged and went on to induction.
All eight timed out. A breadth-first prototype at loop headers recovered
seven, but reached the pending-state limit on Problem19_label10.

## Ordering and coverage

During the exact retry after an abstract error with candidate inputs,
use the existing guard cuts to prioritize combinations of control state
and arithmetic regions. In a separate scheduling key, replace a constant
counter value with the lower endpoint of its region. An arithmetic cell
with no cuts has one region. The first state with each scheduling key
continues immediately. A repeat waits in a FIFO until the depth-first
worklist empties.

Only the original, full key can subsume a state. A deferred state has
already passed the coverage check, so resume at the first instruction
after the header PHIs without checking coverage or counting the header
again. Both queues must drain for a proof. Both count against the pending
limit and the deferred frames also consume the existing copy budget.
Exhaustion leaves the result inconclusive. The arithmetic transfer,
widening and verifier bound schedule are unchanged.

An active depth-first path shares a prefix of recorded edge choices.
Once that traversal ends, a resumed state still has its persistent input
history but no matching edge prefix. Use input-only replay there, the
same fallback as for a full edge log. In either case the ordinary walk
and solver must confirm the violation before reporting a counterexample.

## Results

GCC Release builds with LLVM 23.1.6 and camada 0.27, ILP32 unreach-call
through vereda-wrapper.py with incremental BMC, k-induction and witness
output. Limits were 60 s wall time and 6 GiB of address space per run.
Main ran four tasks at once and the new build ran seven on a shared host.
These are single wall times including compilation.

| Problem and label | Main | New (s) |
|---|---:|---:|
| 11, 20 | timeout | 1.21 |
| 12, 03 | timeout | 1.91 |
| 13, 04 | timeout | 2.01 |
| 15, 37 | timeout | 0.61 |
| 16, 00 | timeout | 0.51 |
| 17, 04 | timeout | 0.81 |
| 18, 01 | timeout | 0.91 |
| 19, 10 | timeout | 4.31 |

The new build found all 100 targeted violations in 0.51–5.21 s each,
median 1.21 s. For each witness I extracted the integer return values
in order, compiled the original C input with GCC -m32 -O0 -fwrapv and
linked a stub that rejected an extra input or an early assertion. All
100 reached the assertion after consuming exactly their witness inputs
(5–37 each). The comparison for the other 92 is against the nightly
run, which used a different machine and compiler build.

Problem07_label20 still timed out. Its closure stopped at the call-stack
guard before proposing any inputs, so this scheduling change does not
apply there.

## Controls

I also checked the 346 nightly successes from Problems 10–19. All 128
previously found violations still produced violation witnesses. Of 218
safe inputs, 217 returned TRUE within the local 65 s control limit.
Problem10_label59 exceeded that limit. A paired rerun with 165 s available
returned TRUE after 80.60 s on main and 78.46 s with this change. Nine
additional paired safety runs, one per represented problem, agreed.

Three regressions exercise a shallow error behind a long arithmetic branch,
an error reachable only by resuming a repeated region, and a finite cycle
where a spurious square value from widening must be eliminated by exact
closure. Each runs in both data models.

Selected closure, induction, replay, candidate and witness tests had
2,496 passes and 87 skips in CTest. The remaining guarded_witness test
received GCC 15 as its Clang argument from this GCC build's CMake
configuration. Running the same script with Clang 23 passed.

Follow-up issues: none
