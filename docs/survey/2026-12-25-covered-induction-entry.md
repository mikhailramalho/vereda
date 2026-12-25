# Reuse the checked visits of a sequential loop

The sequential step normally executes the first k visits from entry before
checking the arbitrary-header obligation. This is necessary when the base
cuts a preceding loop, a nested loop, a recursive call or a suffix. Each
could hide a violation on a path leaving one of those first k visits.

One certificate already exists in the incremental base walk. Its sole
non-false cut occurrence must be the selected loop's bound cut, with a
checkpoint for that header at visit k or later (numbered from zero).
Counting occurrences handles cuts merged into one check. The checkpoint
alone would be insufficient because a summary can also save one. Earlier
visits and their exits were therefore checked by the base, including all
inner work on those paths. The empty invocation path also requires the
walker's existing single-entry audit. Repeated call paths keep replay.

The driver uses this certificate only for a fresh step with a local,
complete base result and no deferred order. The step keeps candidate
initiation, preservation, havoc, hypotheses and the checked visit with
its suffix. It cannot retain a checkpoint that would extend a certificate
to a larger k. The proof of the other steps and the base verdict remain
required. Witness replay continues to run its independent checks.

## Measurements

Against a28b68f2, kinduction_finished_reentered_safe proves at bound 1
instead of 4 on both ILP32 and LP64 with the test's maximum bound of 12.
The base has already covered the four-trip helper inside the first outer
visit. Replaying it with the step's smaller inner bound introduced a cut.
The unsafe twin still reports FAILED.

The first RUN line of 90 Vereda tests (kinduction_sequential, finished,
inner, nested, guard_retirement and candidate families) produced identical
verdicts. Counting main inductive step walk reports, excluding witness
replays, visits to the step walker fell from 788 to 750 and symbols from
12,771 to 12,431. Seventeen programs used fewer symbols and none used
more. These counts measure construction work, not elapsed time.

The add-2-n-u, max-2-u, iio-trig-interrupt and heavy-1 controls retained
their verdicts with max-k-step 13. In particular heavy-1 still has an
open inner cut. It needs its exact replay and generated the same 8,577
symbols over 117 step walks in both builds.

Follow-up issues: none.
