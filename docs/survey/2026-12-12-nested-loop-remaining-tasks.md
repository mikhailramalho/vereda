# Remaining nested-loop tasks from issue #1179

The December 8 inner-transition survey recorded five timeouts. The later relational-exit
work proved nested6. Of the four remaining YAML properties, two already have induction
proofs. The two open FIFO properties, no-overflow and termination, need different kinds of
evidence. No verifier code changed.

## Apache tag bounds

The sep reducer checks the signed bounds `0 <= main__t <= main__tagbuf_len` at several
points. The equality branch at `label_2454` exits before another increment can skip the
limit. Assuming that an arbitrary inner header satisfies every comparison downstream would
be too strong, so the step tries both sides of comparisons there. It drops the negative
range for `%main__t.141` and the nonnegative modular difference `%main__t.141 - %call`;
the latter would put the counter on the wrong side of the length on many visits. The
checked inner transition and the remaining obligations suffice at k=3. The bounded walk
alone still has a reachable cut.

## FIFO reachability

In `do_read_c`, the tests compare `p_last_write` with `c_last_read` and `p_num_write` with
`c_num_read`. A simpler property discharges both. The reader sets `c_dr_pc = 1` and
returns. Its dispatch has no resume branch for 1. The assignment of 2 lies after an
unconditional jump, and only a dispatch from 2 can enter the read-and-check code. The
interval producer proposes `c_dr_pc in [0,2)` for the scheduler headers. The step replaces
the reachable cut in `eval`, retries with header candidates, and proves the property at
k=1. This also explains the log's singleton zero ranges for the consumer count and
last-read value.

Two regression tests cut this dispatch down and pass on main.
`kinduction_nested_dispatch_safe.c` keeps the reachable inner cut and the checked PC range
and proves safe by k-induction after retrying with header candidates.
`kinduction_nested_dispatch_false.c` sets the saved PC to 2, so the second dispatch reaches
the error. Both give the expected verdicts on both widths.

## FIFO signed overflow

The reader cannot increment its counter. The clock increments `t` only when `t < 1`. The
remaining increment is `p_num_write += 1`. Initially `p_num_write = 0` and `q_free = 1`.
One write fills the slot, increments the count and requests an update. The reader never
frees the slot. A writer that finds it full saves `p_dw_pc = 2` and waits. Waking that
writer needs a read event, which the channel update can fire only for a free slot.

So `p_num_write + q_free = 1` holds at the scheduler headers, and a pending channel update
implies a full slot. A writer waiting at PC 2 cannot be runnable there. These facts work
only together: an arbitrary runnable writer at PC 2 bypasses the free-slot check and could
increment a second time even with the count/slot equality on entry. Separate scalar ranges
lose that distinction.

At k=1 the failed claim is `do_write_p` line 183, the producer increment. At k=3 the step
accepts the inner transition and tries its header candidates, and the same increment still
fails. The log holds single ranges for the slot, event and control cells, but no
count/slot equality and no relation between the suspended PC and runnable status. The
global recurrence producer looks for a fixed number of runs of an additive update. Here
the scheduler may stutter, and the write sets a different cell to a constant on just one
dispatch path. The base walk keeps finding an unwinding cut, and a longer base prefix
cannot establish the missing state relation at an arbitrary header.

One option is to build joint candidates from guarded global updates across calls,
including the conditions that let a process resume. Another is to project the reachable
scheduler phases onto the cells the property reads and check those phase predicates for
initiation and consecution at each header. Both need a new producer. A bound of one taken
straight from this benchmark would still need the protocol facts to prove preservation.

## FIFO termination

Initially both threads are runnable. Choose zero for both nondeterministic dispatches in
the first iteration of `eval`. Neither thread runs, the loop returns to its header in the
same scheduler state, and the same choices stay available forever. This gives a finite
prefix and a one-iteration cycle without either counter increment. The termination YAML
expects false.

SCEV cannot bound the outer `start_simulation` loop. The bounded walk keeps finding the
cut in `eval`, and an unwinding cut alone cannot certify an infinite path. Both
recurrent-input audits fail on the return slot of `is_do_write_p_triggered`. Separate
branches set the slot before the shared return; it has lifetime markers, and no one store
dominates the load. The audit rejects it before trying a repeated-state query. Relaxing
just this check would leave another obstacle in `do_read_c`, which loads its local `a`
without setting it on the entry path. Neither function runs on the stuttering iteration.

A path-local recurrence check could validate the prefix, the chosen branches and equality
of all live state on the back edge, without making unrelated dispatch paths pass the same
test. A successful safety step would not supply this witness.

## Measurements

Each row used the ILP32 input and property file named in the YAML, `--incremental-bmc
--k-induction` and a 300-second wall limit including compilation.

| Task and property | Expected | main at 34221465 | main at 5997cd67 |
| --- | --- | --- | --- |
| apache-get-tag.i.p+sep-reducer, unreach-call | true | TRUE, k=3, 41.43 s | TRUE, k=3, 31.76 s |
| pc_sfifo_3, unreach-call | true | TRUE, k=1, 0.65 s | TRUE, k=1, 0.71 s |
| pc_sfifo_3, no-overflow | true | timeout, k=25 base | timeout, k=25 step |
| pc_sfifo_3, termination | false | timeout, k=59 base | timeout, k=61 base |

The timeout rows give the stage in progress at 300 seconds. The no-overflow step stayed
inconclusive through k=23 on both revisions.

Follow-up issues: #1179 stays open for checked relations between scheduler state and conditional counter updates across calls (FIFO no-overflow), and for validating reachable scheduler stuttering cycles when the recurrence audit rejects another path (FIFO termination).
