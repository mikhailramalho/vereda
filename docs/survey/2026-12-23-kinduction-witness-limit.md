# Limit the witness queries after a k-induction proof

After "Proved by k-induction", an unreach-call run with a witness still
walks an extra inductive step to prove more loop invariants for it, and asks
which loop headers are reached. The verdict is printed after this. The
queries had no time limit, so a hard one lost a finished proof. In the full
k-induction run of 2026-12-23 at 60 s, 8,093 k-induction proofs gave a
verdict and 9 were lost here, all inside the extra step.

## Change

Every query that serves only the witness now gets two seconds, the limit
the violation replay already had (#2551). An unknown answer in the extra
step makes it inconclusive, and its invariants are dropped. An unknown
arrival drops the annotation of that loop. The proof is complete before any
of these queries starts, so the verdict cannot change.

## Measurements

The 9 lost tasks, 240 s and 8 GB, on a busy machine:

| Task | Before: s after the proof | After: s after the proof |
| --- | --- | --- |
| operatoramount 33 | no verdict | 2.7 |
| operatoramount 67 | 188.4 | 9.2 |
| operatoramount 93 | no verdict | 2.8 |
| operatoramount 116 | no verdict | 12.4 |
| operatoramount 183 | no verdict | 2.5 |
| functionizing 136 | no verdict | 2.9 |
| sumt7 | 104.8 | 2.1 |
| sumt8 | 141.1 | 2.0 |
| sumt9 | no verdict | 2.2 |

All 9 now answer TRUE; 3 did before.

## Limits

These proofs themselves take most of a minute, so whether each fits in 60 s
still depends on the machine. A query can overrun its limit, because the
solver does not look at the clock while it prepares its input; that explains
the 9.2 and 12.4 s. The walk of the extra step has no limit. Witnesses of
such proofs hold fewer invariants. No regression test covers the limit: the
known cases need about a minute for the proof alone.
