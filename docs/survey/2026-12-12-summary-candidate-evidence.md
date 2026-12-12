# Candidate evidence at summarised headers (#1266)

## Measurement

The baseline is local main at `34221465`. Each of the five benchmark directories
contributed twelve tasks. Selection took YAML tasks with a single input and an
unreach-call property, sorted each directory by the SHA-256 digest of the UTF-8
input path relative to the benchmark C root, then took its first twelve. Runs
used the task's unreach-call property, LLVM 23 clang, `-m32 --incremental-bmc
--k-induction`, and a 60-second limit.

Two temporary log statements identified the stable candidate ID when
`uncheckedCandidates` added a constant failure and when the driver dropped a
finished loop's candidate. A hit requires both events for the same ID in the
same task. A summary message alone cannot establish that a candidate was
proposed at its header, or that the driver retired the loop. A timeout counts
only events observed before the cutoff.

| Directory (12 tasks each) | Any summary | Unchecked candidate | Dropped as unchecked at retirement | Successful | Failed | Timed out |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| loop-acceleration | 9 | 8 | 0 | 8 | 4 | 0 |
| array-examples | 8 | 8 | 0 | 2 | 1 | 9 |
| array-programs | 0 | 0 | 0 | 3 | 0 | 9 |
| loop-invgen | 3 | 2 | 0 | 9 | 0 | 3 |
| loop-lit | 2 | 2 | 0 | 7 | 0 | 5 |
| **Total** | **22** | **20** | **0** | **29** | **5** | **26** |

No sampled step lost a candidate through the reported retirement path.
Twenty tasks created unchecked claims for 46 distinct (task, candidate ID)
pairs. Of those tasks, nine succeeded, five failed and six timed out. Four
other tasks retired a loop. No sampled task dropped a finished candidate.
Changing the result of the candidate query at retirement would therefore
have given zero additional hypotheses to the observed steps. The effect
of also making summaries trigger retirement is a separate, unmeasured question.

For example, `simple_1-2.c` emitted an unchecked claim and proved safety in
the base case at bound 1. In `partial_mod_count_limited_gen.c` the base
retired a loop and retained its candidate after explicit visits. The existing
false finished-candidate regression exercised the drop diagnostic in both
bitnesses and still reached the error.

The measurement gate therefore left the verifier unchanged. There is no
separate post-change run. Current main proved 13 tasks by induction. All 34
definitive verdicts agreed with the YAML expectations. For comparison,
main at `bd20445e` ran the identical sample, giving 28 successes
(12 by induction), five failures and 27 timeouts. Its only differing outcome
was a timeout on `phases_2-2.c`, which current main proved by induction. This
revision difference predates the investigation.

## Coverage

A successful `Walk::summarise` records the loop in `summarised` for reporting.
It returns before the ordinary unrolling path records a finished header. The
driver retires eligible headers from the base walk's completion evidence after
their predecessors have retired. It evaluates a finished loop's candidates
only when the base needs a larger bound. A base proof or counterexample can
therefore finish a task without querying those candidates. The second caller
of `uncheckedCandidates`, `iterateRest`, requires the termination property.

For an exact SCEV summary starting at absolute iteration `begin`, the body
index spans `begin <= k < trips`. Its existential guarded candidate failure
represents the disjunction of the individual header failures in that interval.
The final header at `trips` requires a separate check, including when there are
zero body iterations. Checking only the endpoints would miss an interior
failure. A resumed summary also needs the checkpoint's prefix claims. A fresh
summary represents the first header at index zero. For a zero-trip loop the
final-header check covers that visit. Guard and operand values
must describe the same reachable arrivals as the explicit checks. A path
that terminates in an earlier body iteration cannot justify treating a later
header as reached. Header operands must use the values at the represented
iteration, including
memory for any scalar global a candidate reads. Entry memory alone cannot
justify such a predicate where the loop may write that global. A summary of an
outer loop also cannot stand as header evidence for a skipped inner loop.

Follow-up issues: none; whether letting a completed summary retire its loop gains proofs stays in #1266.
