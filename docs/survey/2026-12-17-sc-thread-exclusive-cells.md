# Thread-exclusive locations and bounded SC ranks

The protected-loop example in nightly run 49973052952 has one worker.
No other thread accesses its counter or either mutex, yet each read searched
earlier writes and the solver reconstructed long chains of increasing ranks.
The global declarations alone say little about interference.

For #55, classify the complete bounded event ledger after splitting concrete
accesses at every overlap boundary. Distinct spans have independent sources.
One symbolic address keeps the full byte alias search. Synchronization
objects have a separate namespace. For an exact span accessed by one thread,
program order determines its value. Track whether any write ran and select
the latest enabled value. Read the pre-state of a read-modify-write before
updating it. Preserve every guard and instruction clock, including failing
prefixes and stopped acquisitions. The classification is recomputed at each
bound. Shared cells retain the partial-order constraints.

Compress distinct clock values to consecutive positive ranks, preserving
ties. For instruction i in a chain of length L, at least i − 1 ranks precede
it and at least L − i follow it. With N instructions in all chains its rank
therefore lies between i and i + N − L. Subtracting i leaves a nondecreasing
sequence. Conversely any such gaps give strictly increasing local ranks.
Disabled instructions remain in the chains. Multiple events for one
instruction share a rank.

## Measurements

Against 3ca59f952, the 44 Goblint 13-privatized tasks with unreach-call,
ILP32 and unwind three took 12.862 s and 4.381 s in summed verifier time
before and after. Both runs returned 26 successful, 10 failed and 8 unknown,
with identical per-task verdicts. Cases 24 and 27 fell from 0.582 and
0.809 s to 0.220 and 0.249 s. Case 69 fell from 8.597 to 2.375 s.

In incremental runs with a 100 s limit, case 52 completed bound 63 in
48.330 s of solving with 1566 MB peak before and 1.315 s with 120 MB after.
It reached bound 127 before and 511 after. Case 69 reached bound 7 before
and 15 after. Both still timed out. Finite exploration cannot prove safety
by exhausting the infinite worker in case 52.

For a paired sample from the nightly ReachSafety-Concurrency tasks that
timed out or exhausted memory, take the first ten expected-false cases in
shard order. These were Goblint race cases 06, 24, 37, 61 and 84 and
pthread-wmm mix001 through mix005. Use the task data model, incremental
BMC and k-induction flags, 100 s and 3500 MiB of address space per task.
The baseline had six memory failures and four timeouts. The new encoding
found the expected counterexamples for mix001 through mix004 in 42.2,
55.0, 45.5 and 61.1 s respectively. Three tasks exhausted memory and
three timed out. These counts apply only to that sample.

All 285 SC tests passed, including native replay and a conditional
read-modify-write with a tied independent instruction clock.

Follow-up issues: none
