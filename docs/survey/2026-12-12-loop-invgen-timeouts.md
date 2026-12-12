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


## Signed ranges across sequential loops

At c3eebfb3c, which includes 41344ceb4, the Apache nlh reducer's unreach-call property again timed out at 60 seconds. Its first loop starts `t` at zero and checks the increment against `tagbuf_len - 1`. An early exit carries the increment through several LLVM phi nodes. A path that skips the first loop also reaches the merge. At the second header, the carried value can equal the limit.

On the existing candidate retry, a signed less-than or inequality continuation test on a unit counter identifies a potential limit. The producer follows the tested value and counter through exit phis, merges and constant additions to a sibling loop's entry phi. It proposes the constant starting value as a lower bound at both headers. For a test on the increment it proposes a strict upper bound at the source header and an inclusive one at the receiving header. A test on the current counter suggests an inclusive upper bound at both. Upper bounds are expressed as ranges of wrapping differences. Both headers get independent claims, so bypass paths participate in initiation and changes in the second loop participate in preservation.

The Apache step checked both headers at induction bound one and gave SUCCESSFUL in 3.23 seconds, including compilation. The negative fixture writes `-1` on a back edge of the receiving loop. At bound one, preservation refutes the proposed nonnegative range at the second header. At bound three, the base walk reaches `reach_error`.

The full 64-property rerun gave 57 SUCCESSFUL, one expected FAILED and 6 timeouts. The Apache reducer was the only verdict change from the enclosing-counter sample. The remaining safety timeout is half_2 no-overflow.

Follow-up issues: #1615 stays open for the two accumulator phases of half_2 under no-overflow, progress proofs for the terminating loops, and reachable cycles for SpamAssassin-loop and string_concat-noarr.
