# Linear base growth between inner-transition retries

Issue #1179 named four properties that timed out under incremental BMC with
k-induction: loop-invgen/nested6, apache-get-tag.i.p+sep-reducer, and
systemc/pc_sfifo_3 (unreach-call, and the expected-false termination one).

## Where they stand on main

pc_sfifo_3 unreach-call now proves at bound 1 in 0.8 s; the candidate work
since the issue was filed covers it.

nested6 and apache-get-tag still time out at 300 s, yet both prove with
`--k-induction-parallel` (4.2 s and 35.5 s). The step finds its invariants;
the sequential run spends its time in the base case. Since #1924 the
sequential driver checks one more base bound before each inner-transition
retry, and it took that bound from the doubling schedule. nested6 needs about
seven retries at step depth one (inner cut, header, comparison and relational
candidates at two inner headers), so the base went 3, 7, 15, 31, 63, 127: the
solve at 63 took 138 s and the one at 127 never finished. The step solves
took milliseconds.

## Change

A retry now grows the base by one k-step instead of doubling it. The base
still advances before every retry, as #1924 requires, and the main loop keeps
its doubling schedule. Nothing in either proof changes: every base bound is
checked in full, and every step obligation (candidate entry and preservation,
properties, unwinding cuts) is kept. Only the order of base bounds differs.

## Results

60 s per run, unreach-call, ILP32, `--k-induction`, main against this change.

| Task | Main | Change |
|---|---|---|
| nested6 | timeout | TRUE, 7.0 s |
| apache-get-tag.i.p+sep-reducer | timeout | timeout |
| pc_sfifo_3 unreach-call | TRUE, 0.8 s | TRUE, 0.8 s |
| pc_sfifo_3 termination (expected false) | timeout | timeout |

On a 30-task sample (the 29 loop-invgen unreach-call tasks and
loop-new/count_by_1_variant) the change gains three TRUE answers (nested6,
SpamAssassin-loop, SpamAssassin-loop.i.v+cfa-reducer) and loses none; no
verdict changed otherwise, and all agree with the expected ones. id_build's
reducer variants fall from about 15 s to under 2 s. The softsign regression,
whose counterexample lies at base bound 63, now takes 63 s instead of 38 s:
the base reaches that bound after more retries.

## What remains

apache-get-tag.i.p+sep-reducer proves at step depth 3, but each new depth
re-learns the same inner transition and candidates through the same retries,
and each retry now costs a base bound whose solve grows from 14 s at bound 7
to 145 s at bound 11. Keeping the inner refinement from one step depth to the
next would remove those retries (#2046).

pc_sfifo_3's termination property needs a proof of non-termination. The
scheduler loop never repeats a state (the read and write counters grow), so
no lasso exists, and a recurrent-set argument would be needed. That is a
separate mechanism, not a k-induction one, and is not part of this change.

Follow-up issues: #2046
