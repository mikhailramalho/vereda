# First-bound frame queries in Linux drivers

The December 5 survey split #970's original 444 cases into 298 first walks
and 146 first solves. A separate comparison uses the 34 cases in the
49d1f9767 driver rerun that timed out at bound one without a completed
solve. Both runs below used incremental BMC with k-induction, LP64,
unreach-call and a 60 second wall limit. Times are single observations
under varying load.

| Outcome | d157e5a35 | Changed |
|---|---:|---:|
| Still walking | 11 | 8 |
| Still solving | 23 | 24 |
| Expected FALSE_REACH | 0 | 2 |

Stack samples during the first walk caught poseidon, hpsa and the cpp
variant of dp83640 solving optional dynamic frame obligations. In poseidon
the proposed offset was symbolic, which would reject the proposal after
the query regardless of the answer. Check the offset and each candidate
object before trying to prove its selection. The other two drivers pulled
more than 4,096 distinct terms into the interference query. Use that size
as a conservative cost heuristic for optional frame queries. Above it the
walker declines the summary and unrolls normally. This can require a larger
unwind bound for a valid writer. Every accepted summary still needs its
frame proof. The limit does not apply to program properties.

With the offset check alone poseidon printed the error trace and then
blocked on induction candidates for completed loops. Skip that solver
call once the base case has found an assertion failure. No step can use
those results. Candidate evidence starts false and the proof path is
unchanged.

| Driver | Original first walk (s) | Changed first walk (s) | Changed outcome |
|---|---:|---:|---|
| poseidon | timeout | 5.45 | FALSE_REACH in 20.79 s |
| dt3155v4l | timeout | 7.04 | FALSE_REACH in 22.87 s |
| usb-storage | timeout | 15.34 | solve timeout |
| dp83640 cpp | 40.22 | 6.49 | solve timeout |
| dp83640 cilled | 1.45 | 3.74 | solve timeout |
| hpsa | timeout | timeout | walk timeout |

Both failures produced violation witnesses with targets. A later hpsa
sample was in the memory function size query in Walk::single. The cilled
dp83640 sample on main and the cpp sample after the change both showed
Bitwuzla producing array read-over-write lemmas in the property solve.

The first six TRUE cases in driver input order remained TRUE. The summary,
base case, retirement, sequential induction and retired witness selection
passed 254 configurations with 24 skips. The new large-guard regression
unwinds to the failure at both widths. The driver-retirement mutation
produced false proofs at both widths and was caught. The exploratory
driver-retired-candidate mutation left both verdicts FAILED on both
versions, as in the December 15 guard survey.

Follow-up issues: #2068
