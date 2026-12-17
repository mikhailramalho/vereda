# First-bound frame queries in Linux drivers

The December 5 survey split #970's original 444 cases into 298 first walks
and 146 first solves. A separate comparison uses the same 34 cases from
the 49d1f9767 driver rerun that timed out at bound one without completing
a solve. All three runs used incremental BMC with k-induction, LP64,
unreach-call and a 60 second wall limit. The last two columns compare the
first revision of #2069 with the uncapped revision before merging main.
Times are single observations under varying load.

| Outcome | d157e5a35 | Capped 2eeb427a9 | Uncapped 893f0dd3b |
|---|---:|---:|---:|
| Still walking | 11 | 8 | 7 |
| Still solving | 23 | 24 | 25 |
| Expected FALSE_REACH | 0 | 2 | 2 |

Stack samples during the first walk caught poseidon, hpsa and the cpp
variant of dp83640 solving optional dynamic frame obligations. In poseidon
the proposed offset was symbolic, which would reject the proposal after
the query regardless of the answer. Check the offset and each candidate
object before trying to prove its selection. Only a concrete non-null
object can be used. Keep the full reachability and interference proofs
for all viable proposals.

With the offset check alone poseidon printed the error trace and then
blocked on induction candidates for completed loops. Skip that solver
call once the base case has found an assertion failure. No step can use
those results. Candidate evidence starts false and the proof path is
unchanged.

| Driver | Original walk (s) | Capped walk (s) | Uncapped walk (s) | Uncapped outcome |
|---|---:|---:|---:|---|
| poseidon | timeout | 5.45 | 1.74 | FALSE_REACH in 9.71 s |
| dt3155v4l | timeout | 7.04 | 3.94 | FALSE_REACH in 15.33 s |
| usb-storage | timeout | 15.34 | 9.79 | solve timeout |
| xen-blkfront | timeout | timeout | 28.14 | solve timeout |
| dp83640 cpp | 40.22 | 6.49 | 29.60 | solve timeout |
| dp83640 cilled | 1.45 | 3.74 | 1.01 | solve timeout |
| hpsa | timeout | timeout | timeout | walk timeout |

The discarded 4,096-node limit could turn a valid summary into a loop
requiring more unwinding. It sped up the cpp dp83640 walk, reducing
peak walk memory to 99 MB versus 531 MB uncapped. Both solves timed out.
No completed walk or verdict depended on the limit. Both versions wrote
violation witnesses with targets for poseidon and dt3155v4l. The capped
runs took 20.79 s and 22.87 s respectively. A capped hpsa sample was
in the memory function size query in Walk::single. The cilled dp83640
sample on main and the capped cpp sample both showed Bitwuzla producing
array read-over-write lemmas in the property solve.

The first six TRUE cases in driver input order remained TRUE across
all three builds. The large-guard regression checks that the writer
still summarises and the failure remains visible at both widths.

Follow-up issues: #2068
