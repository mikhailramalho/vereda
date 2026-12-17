# Dynamic frames for preceding array writers (#1994)

A writer with two stores can still define one independent cell per
iteration. In the step for a later loop, use the same interference check
as the base case under the actual entry guard and index range. The trial
walk has private claims, arrivals and trace. It cannot select a step
header, record candidate evidence or publish inner cuts. The real walk
still checks the representative iteration. A failed proof leaves the
ordinary transition available.

## Which steps benefit?

At 63472c774, temporary counters recorded 353 refusals across 40 of the
165 unreach-call tasks studied in #1206. None was in an active transition.
A second run of those 40 tasks tried the frame check but kept the fallback
even on success. The table counts entries into the frame proof, uncached
solver calls from its reachability checks and proposals that also passed
the object and field checks. Earlier eligibility checks can reject a
proposal before a probe. Counts include retries up to the time limit.

| Family | Tasks with refusals | Probes | Solver calls | Eligible |
|---|---:|---:|---:|---:|
| array-examples | 23 | 57 | 47 | 11 |
| array-programs | 9 | 21 | 12 | 13 |
| array-industry-pattern | 6 | 21 | 21 | 2 |
| loop-acceleration | 2 | 4 | 4 | 0 |

The separate affine_hull_outer_loop_safe control had 65 extra calls
inside transitions across both widths through bound 9 or timeout. Only
four proposals passed. Even accepting them gave UNKNOWN on 32-bit and
timed out on 64-bit, as on the base. Keep the early refusal for active
transitions and nested invocations. In those contexts repeated visits
would each need a proof under a different guard.

## Results

Both versions ran all 165 tasks at sv-benchmarks eb5dbd4c217 with the
YAML data model, incremental BMC, k-induction, maximum bound 2049, 3 GiB
address limit and 10 seconds wall including compilation. The base had
diagnostic counters and the final version had none. Runs overlapped other
work. Counts are TRUE, FALSE, UNKNOWN and timeout, respectively.

| Family | Base | Change |
|---|---|---|
| array-examples | 38 / 10 / 18 / 23 | 39 / 10 / 20 / 20 |
| array-programs | 5 / 0 / 3 / 8 | 6 / 0 / 2 / 8 |
| array-industry-pattern | 1 / 3 / 6 / 7 | 1 / 3 / 4 / 9 |
| loop-acceleration | 22 / 18 / 0 / 3 | 22 / 18 / 0 / 3 |

All definitive results agreed with the metadata. Both gains were TRUE by
induction at bound 1. copysome2-1 went from UNKNOWN at 2049 (3.68 s) to
TRUE (0.68 s). standard_running-2 went from timeout to TRUE (0.82 s).
An instrumented run accepting the summaries counted four extra frame
queries for copysome2-1 and none for standard_running-2, whose two step
proofs folded. The other changes were between UNKNOWN and timeout.
array_mul_init and array_monotonic finished in 9.94 and 9.92 seconds on
the base and reached bound 2049 before timing out with the change.
standard_partial_init_ground and sanfoundry_02_ground went the other way.

At both widths with unwind 4, summary_nested_store_repeated already used
a static summary without a frame query. summary_nested_store_alias made
one unsuccessful interference query and failed its unwinding assertion.
Neither reached the induction refusal through bound 9. The new conditional
overwrite regression goes from UNKNOWN to TRUE at bound 1 on both widths.
The overlapping read regression rejects one base and two step probes per
width and proves the copy via the written prefix without a summary.

Follow-up issues: #1994
