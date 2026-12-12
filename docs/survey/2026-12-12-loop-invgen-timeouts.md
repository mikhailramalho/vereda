# Enclosing counter bounds on loop-invgen

Main at bd20445e timed out on the nine properties identified in the inner-exit survey. Two of the four safety timeouts share an enclosing loop whose carried value sets a bound or a starting value for the inner loop.

In heapsort, bounding `r` by one million lets the inductive step choose `n < r`. The assertions in the nest already compare the enclosing phis `r` and `l` with the actual input `n`. Waiting for a reachable inner cut to propose these comparisons is too late when an assertion fails first. On the existing additional-candidate retry the producer also offers signed comparisons between an enclosing header phi and a loop-invariant variable. In this example the step retains the inclusive upper bounds and drops their inverses. The inner guard can then supply the rest of the proof.

In nest-if3, `l` starts positive but may advance by one on each outer iteration. Its signed lower bound alone admits an increment at the signed maximum. The outer counter `k` starts at one and always advances by one. The candidate producer reuses the existing back-edge offset analysis when a signed counting loop encloses another loop and a same-width phi has updates of both zero and one. It proposes that the growth of the optional counter and the number of iterations minus that growth each lie in the signed nonnegative range. Together with the input limits and the existing interval for `k`, those claims bound the start of the inner loop.

Both proposals use the verifier's wrapping bit-vector arithmetic. The step checks initiation and preservation before accepting a proof. A failed candidate is discarded. The signed interpretation of a wrapping difference is itself part of the checked claim.

## Measurements

Each YAML property with an expected verdict ran with its own input, property file and data model, incremental BMC and k-induction. The 60-second wall limit included compilation. Times are guides from a loaded machine. The comparison is main at bd20445e against this change on main at 4ad277e50.

## Results

Main gave 54 SUCCESSFUL, 1 expected FAILED and 9 timeouts. The changed verifier gave 56 SUCCESSFUL, 1 expected FAILED and 7 timeouts. The table shows the nine original timeouts.

| Task | Property | Expected | Main | Seconds | Changed | Seconds |
| --- | --- | --- | --- | ---: | --- | ---: |
| SpamAssassin-loop | termination | false | TIMEOUT | 60.01 | TIMEOUT | 60.01 |
| apache-get-tag.i.v+nlh-reducer | unreach-call | true | TIMEOUT | 60.01 | TIMEOUT | 60.01 |
| apache-get-tag | termination | true | TIMEOUT | 60.00 | TIMEOUT | 60.01 |
| half_2 | no-overflow | true | TIMEOUT | 60.01 | TIMEOUT | 60.01 |
| half_2 | termination | true | TIMEOUT | 60.01 | TIMEOUT | 60.01 |
| heapsort | termination | true | TIMEOUT | 60.00 | TIMEOUT | 60.01 |
| heapsort | unreach-call | true | TIMEOUT | 60.01 | SUCCESSFUL | 1.37 |
| nest-if3 | unreach-call | true | TIMEOUT | 60.01 | SUCCESSFUL | 1.76 |
| string_concat-noarr | termination | false | TIMEOUT | 60.01 | TIMEOUT | 60.01 |

Follow-up issues: #1615 stays open for signed ranges carried between sequential loops (the Apache reducer), the two accumulator phases of half_2 under no-overflow, progress proofs for the terminating loops, and reachable cycles for SpamAssassin-loop and string_concat-noarr.
