# Inner-exit shapes on loop-invgen

Issue #1198 asked the step to propose relations for three inner-loop exit
shapes: an unsigned comparison, a fixed stride other than one, and an inner
counter advanced on some paths and carried into an enclosing header. Of the 64
loop-invgen properties, nine time out at 60 seconds: three unreach-call, five
termination and one no-overflow. None of the nine needs any of the three
shapes, so no code was written.

## Why each timeout remains

| Task | Property | Shape and missing proof |
| --- | --- | --- |
| SpamAssassin-loop | termination | Inner updates on some paths. The two paths advance `(i,j)` by `(1,1)` or `(2,3)`. The outer loop can stall forever: with `len = 1` and `bufsize = 4` the inner loop never runs and `i` stays zero. Finding this reachable cycle needs a nontermination witness. The safety property already proves. |
| apache-get-tag.i.v+nlh-reducer | unreach-call | None. The loops run one after the other and test equality. A step that starts with a negative carried `t` can break the lower-bound assertion. The signed range of `t` must hold along the paths between loop headers. |
| apache-get-tag | termination | None. The optional increment is in the second of two loops in sequence. The proof needs progress to the equality exit: the equality test in between stops an optional extra increment from skipping the limit. The bounded walk still reaches the unwinding assertion. |
| half_2 | no-overflow | None. The first of two loops in sequence has stride two. The log shows the step already tries the guarded overshoot candidate and the affine relation between counter and accumulator. A proof must bound the signed updates, including the decrement of `k` across the two phases. The refined step stays inconclusive. |
| half_2 | termination | None. The termination analysis reports the flat stride-two loop as unbounded. While it runs, `0 <= i < n <= 1000000`, so adding two is safe and shrinks the distance to the exit. The loop may cross the limit by one. |
| heapsort | termination | The inner loop can optionally increment `j`, then break or double it, so its update has a variable stride. The loop reported unbounded is the outer one: each iteration reduces either `l` or `r`. Proving progress also needs the inner loop to finish. |
| heapsort | unreach-call | Same optional increment and doubling. A break can exit with `j <= r`, so no constant overshoot describes the exits. The assertion `j <= n` needs the enclosing relation `r <= n` while `j <= r`. The logged range `r < 1000001` loses the link to this input's `n`. |
| nest-if3 | unreach-call | None. The inner counter `i` always advances by one. The optional increment of `l` belongs to the outer loop. The step needs a positive inner start on each outer iteration. An upper bound from the initial `l` and the number of outer iterations would also rule out wrapping while keeping positivity. |
| string_concat-noarr | termination | None. Two unit-stride loops in sequence can reach a self-loop; 100 iterations of the first loop reach it directly. The missing piece is a reachable nontermination witness. |

The earlier [inner-exit shape count](2026-12-08-inner-exit-shape-count.md)
gives the step models for the negative `t` and `r > n` cases; the reasons above
build on them. Its 300-second results came from an older binary.

## Decision

Only SpamAssassin-loop and heapsort update an inner counter on some paths.
Neither carries an exit counter whose relation to an enclosing bound would
discharge the open property, so extending the candidates for either would add
solver work without closing the proof. The stride-two counter in half_2 has no
enclosing loop. No timed-out task has an unsigned inner exit.

The existing retry already builds candidates after an inconclusive inner
transition: a comparison or update suggests a relation, initiation checks that
it holds on entry, consecution checks that the back edge keeps it, and a
refuted candidate is dropped. An unsigned order across an addition would also
need reasoning about wraparound before a proof could use it.

## Measurements

Each property with an expected verdict ran on its own at `-m32` with
`--incremental-bmc --k-induction` under a 60-second limit, compilation
included: 29 unreach-call properties and 35 termination and no-overflow ones.
Both revisions gave 54 SUCCESSFUL, one expected FAILED and nine timeouts, and
all 64 verdicts agreed. Unreach-call accounted for 25 SUCCESSFUL, one FAILED
and three timeouts.

| Task | Property | Expected | main at bd20445e | Seconds | main at 342214651 | Seconds |
| --- | --- | --- | --- | ---: | --- | ---: |
| MADWiFi-encode_ie_ok | no-overflow | true | SUCCESSFUL | 0.28 | SUCCESSFUL | 0.30 |
| MADWiFi-encode_ie_ok | termination | true | SUCCESSFUL | 0.17 | SUCCESSFUL | 0.18 |
| MADWiFi-encode_ie_ok | unreach-call | true | SUCCESSFUL | 1.67 | SUCCESSFUL | 1.70 |
| NetBSD_loop | no-overflow | true | SUCCESSFUL | 0.18 | SUCCESSFUL | 0.21 |
| NetBSD_loop | termination | true | SUCCESSFUL | 0.18 | SUCCESSFUL | 0.21 |
| NetBSD_loop | unreach-call | true | SUCCESSFUL | 0.19 | SUCCESSFUL | 0.21 |
| SpamAssassin-loop.i.v+cfa-reducer | no-overflow | true | SUCCESSFUL | 0.19 | SUCCESSFUL | 0.22 |
| SpamAssassin-loop.i.v+cfa-reducer | unreach-call | true | SUCCESSFUL | 2.61 | SUCCESSFUL | 2.55 |
| SpamAssassin-loop | termination | false | TIMEOUT | 60.01 | TIMEOUT | 60.00 |
| SpamAssassin-loop | unreach-call | true | SUCCESSFUL | 1.99 | SUCCESSFUL | 1.90 |
| apache-escape-absolute.i.v+cfa-reducer | no-overflow | true | SUCCESSFUL | 0.18 | SUCCESSFUL | 0.17 |
| apache-escape-absolute.i.v+cfa-reducer | unreach-call | true | SUCCESSFUL | 0.34 | SUCCESSFUL | 0.39 |
| apache-escape-absolute | no-overflow | true | SUCCESSFUL | 0.21 | SUCCESSFUL | 0.22 |
| apache-escape-absolute | termination | true | SUCCESSFUL | 0.19 | SUCCESSFUL | 0.21 |
| apache-escape-absolute | unreach-call | true | SUCCESSFUL | 0.35 | SUCCESSFUL | 0.34 |
| apache-get-tag.i.p+lhb-reducer | unreach-call | true | SUCCESSFUL | 2.27 | SUCCESSFUL | 2.29 |
| apache-get-tag.i.p+nlh-reducer | unreach-call | true | SUCCESSFUL | 9.23 | SUCCESSFUL | 8.93 |
| apache-get-tag.i.p+sep-reducer | unreach-call | true | SUCCESSFUL | 44.88 | SUCCESSFUL | 28.83 |
| apache-get-tag.i.v+lhb-reducer | no-overflow | true | SUCCESSFUL | 0.27 | SUCCESSFUL | 0.18 |
| apache-get-tag.i.v+lhb-reducer | unreach-call | true | SUCCESSFUL | 4.13 | SUCCESSFUL | 1.64 |
| apache-get-tag.i.v+nlh-reducer | unreach-call | true | TIMEOUT | 60.01 | TIMEOUT | 60.00 |
| apache-get-tag | termination | true | TIMEOUT | 60.01 | TIMEOUT | 60.00 |
| apache-get-tag | unreach-call | true | SUCCESSFUL | 1.15 | SUCCESSFUL | 0.87 |
| down | termination | true | SUCCESSFUL | 0.36 | SUCCESSFUL | 0.16 |
| down | unreach-call | true | SUCCESSFUL | 0.43 | SUCCESSFUL | 0.16 |
| fragtest_simple | termination | true | SUCCESSFUL | 0.38 | SUCCESSFUL | 0.15 |
| fragtest_simple | unreach-call | true | SUCCESSFUL | 0.38 | SUCCESSFUL | 0.20 |
| half_2 | no-overflow | true | TIMEOUT | 60.01 | TIMEOUT | 60.00 |
| half_2 | termination | true | TIMEOUT | 60.01 | TIMEOUT | 60.00 |
| half_2 | unreach-call | true | SUCCESSFUL | 1.19 | SUCCESSFUL | 1.12 |
| heapsort | termination | true | TIMEOUT | 60.00 | TIMEOUT | 60.00 |
| heapsort | unreach-call | true | TIMEOUT | 60.00 | TIMEOUT | 60.00 |
| id_build.i.p+nlh-reducer | no-overflow | true | SUCCESSFUL | 0.62 | SUCCESSFUL | 0.34 |
| id_build.i.p+nlh-reducer | unreach-call | true | SUCCESSFUL | 1.25 | SUCCESSFUL | 0.85 |
| id_build.i.p+sep-reducer | no-overflow | true | SUCCESSFUL | 0.51 | SUCCESSFUL | 0.40 |
| id_build.i.p+sep-reducer | unreach-call | true | SUCCESSFUL | 1.25 | SUCCESSFUL | 0.89 |
| id_build.i.v+lhb-reducer | no-overflow | true | SUCCESSFUL | 0.51 | SUCCESSFUL | 0.36 |
| id_build.i.v+lhb-reducer | unreach-call | true | SUCCESSFUL | 0.61 | SUCCESSFUL | 0.69 |
| id_build | no-overflow | true | SUCCESSFUL | 0.33 | SUCCESSFUL | 0.22 |
| id_build | termination | true | SUCCESSFUL | 0.16 | SUCCESSFUL | 0.14 |
| id_build | unreach-call | true | SUCCESSFUL | 0.60 | SUCCESSFUL | 0.56 |
| id_trans | no-overflow | true | SUCCESSFUL | 0.15 | SUCCESSFUL | 0.15 |
| id_trans | termination | true | SUCCESSFUL | 0.15 | SUCCESSFUL | 0.14 |
| id_trans | unreach-call | false | FAILED | 0.15 | FAILED | 0.14 |
| large_const | no-overflow | true | SUCCESSFUL | 0.17 | SUCCESSFUL | 0.16 |
| large_const | termination | true | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.14 |
| large_const | unreach-call | true | SUCCESSFUL | 0.18 | SUCCESSFUL | 0.17 |
| nest-if3 | termination | true | SUCCESSFUL | 0.15 | SUCCESSFUL | 0.14 |
| nest-if3 | unreach-call | true | TIMEOUT | 60.00 | TIMEOUT | 60.00 |
| nested6 | no-overflow | true | SUCCESSFUL | 0.18 | SUCCESSFUL | 0.17 |
| nested6 | termination | true | SUCCESSFUL | 0.16 | SUCCESSFUL | 0.14 |
| nested6 | unreach-call | true | SUCCESSFUL | 4.71 | SUCCESSFUL | 3.82 |
| nested9 | no-overflow | true | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.17 |
| nested9 | termination | true | SUCCESSFUL | 0.16 | SUCCESSFUL | 0.14 |
| nested9 | unreach-call | true | SUCCESSFUL | 0.96 | SUCCESSFUL | 0.85 |
| sendmail-close-angle | no-overflow | true | SUCCESSFUL | 0.22 | SUCCESSFUL | 0.15 |
| sendmail-close-angle | termination | true | SUCCESSFUL | 0.17 | SUCCESSFUL | 0.14 |
| sendmail-close-angle | unreach-call | true | SUCCESSFUL | 0.60 | SUCCESSFUL | 0.42 |
| seq-3 | termination | true | SUCCESSFUL | 0.18 | SUCCESSFUL | 0.14 |
| seq-3 | unreach-call | true | SUCCESSFUL | 0.21 | SUCCESSFUL | 0.16 |
| string_concat-noarr | termination | false | TIMEOUT | 60.00 | TIMEOUT | 60.00 |
| string_concat-noarr | unreach-call | true | SUCCESSFUL | 0.17 | SUCCESSFUL | 0.16 |
| up | termination | true | SUCCESSFUL | 0.15 | SUCCESSFUL | 0.14 |
| up | unreach-call | true | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.15 |

Follow-up issues: #1615.
