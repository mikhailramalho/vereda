# Unsigned scalar bounds within a dispatch

For #2010 each abstract loop invocation saves the merged incoming values
of initialized integer globals in its write set. An arbitrary header can
assume that each such value is at least its snapshot in unsigned order.
The initial comparison holds by equality. The first arbitrary iteration
checks each comparison again on every guarded back edge, before removing
paths for assumed assertions. This includes inner loops and the loops
whose exits feed a later step. An exit can itself decrease the value.
The walker executes that exit normally.

A proof must discharge all these obligations. A violation removes the
proposal for that header and global and rebuilds the step. An undecided
obligation cannot establish a proof. Only rejection history is shared
between calls. A reset between calls establishes a new lower bound.
The snapshots stay local to the proof and do not appear in witnesses.
Uninitialized-byte checking skips these proposals.

The nested two-call regression went from UNKNOWN to TRUE at bound one.
With a decrement in the inner loop, the verifier drops the bound and
returns UNKNOWN at one. At three the base finds the error.
A separate reset from at least ten to zero leaves the second dispatch
free to reach two. It stays UNKNOWN at one and fails at three.

## Worker protocols

The [finite-loop measurements](2026-12-17-finite-sequential-steps.md)
explain why the original signatures exclude the workers. Here both builds
use copies from sv-benchmarks eb5dbd4c217 with an unused void pointer
parameter on thr1 and thr2. The property is unreach-call with ILP32,
incremental BMC and k-induction up to bound one. The baseline is 88dfe9cd5.
Times in seconds and peak memory in MB come from concurrent runs.

| Input | Baseline | Seconds | MB | Entry bounds | Seconds | MB |
| --- | --- | ---: | ---: | --- | ---: | ---: |
| cs_dekker | UNKNOWN | 3.399 | 111 | UNKNOWN | 4.590 | 134 |
| cs_dekker_unfair | UNKNOWN | 5.086 | 126 | UNKNOWN | 4.511 | 127 |
| cs_lamport | UNKNOWN | 13.271 | 217 | UNKNOWN | 6.434 | 157 |
| cs_szymanski | UNKNOWN | 5.473 | 142 | TRUE | 38.739 | 1058 |

Szymanski now completes all sequential steps, at substantially higher
cost. The other three still have an inconclusive step for the final
error check. Round order alone leaves open what the protocol permits
the peer to write between the marker store and its test.

## Isolating the recorded backward rounds

In separate diagnostic copies I removed the final error assertion and
called reach_error immediately before the indicated marker store if
the current round was below a saved local byte. This tests the
[recorded examples](2026-12-12-seq-pthread-pointer-array-step.md)
directly, without restricting scheduler choices. All four checks proved
TRUE at one. These results apply only to the round comparisons.

| Input | Snapshot | Marker | Seconds | MB |
| --- | --- | --- | ---: | ---: |
| cs_dekker | First flag2 store of 1 | x set to 1 | 9.935 | 225 |
| cs_dekker_unfair | First flag1 store of 1 | x set to 0 | 10.123 | 230 |
| cs_lamport | Entry to thr2 | X set to 1 | 37.616 | 352 |
| cs_szymanski | flag2 set to 4 | x set to 1 | 12.698 | 571 |

Follow-up issues: none.
