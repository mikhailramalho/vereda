# Retain the exact state through finite loop nests

In run 51662789714 the eleven neural-network cases in #2729 finished
at base bound 31. After #2692 retired loops the base had already
discharged, there were fewer retries with inner transitions. In run
51737267461 the step reached a difficult arbitrary-state query before
the base completed. For `sll_2x20x20x1_case_5_safe`, main f355d3d0b
reached a step with 84 inputs. Only two are program inputs.

Giving the base extra turns during replay recovered these proofs but
could starve the first step. The review example establishes a square
invariant in one step, yet waiting for the base to advance through the
setup loop delayed that proof for over 130 seconds. I removed the
replay callback. The base and induction keep their original schedules.

## Finite nests

The walker already computes the full instruction cost of a nest from
the inside out. Each parent multiplies the entire cost of its children
by its own trips. A second check compared the product of two adjacent
trip counts with the limit for a single loop. That rejected short
nests even when their total instruction cost fit, and did not measure
the full product for deeper nests. Apply the trip limit to each loop
and use the recursive instruction estimate for the aggregate cost.
Every back edge must still disappear under guarded execution.

## Floating-point proofs

A step that never introduces an arbitrary header can split input
intervals just as the base does. Keep the prefix in the ordinary
floating-point encoding until a header needs arbitrary state. Otherwise
each abstract operation and its defining equation both enter the box
solver. On the traced case this took 8,173 nodes. On the largest case
the version with both encodings took 113 CPU seconds. Once the step
introduces arbitrary state, keep the nonbranching interval check and
the ordinary refinement path.

## Checks

On Clang 23 Release with the ILP32 incremental unreach-call wrapper
and k-induction, all eleven cases proved at k=1. Ten took 0.77 to
34.74 CPU seconds. The traced case took 1.00 CPU second with 3,051
nodes and two inputs. The largest, 4x20 case 5, took 74.64 CPU seconds
on a busy machine, above the nightly 60 s limit. It refuted 18,089
boxes with 3,099 nodes, the same work as the complete base proof.
Both Triplicated controls from #2692 still proved at k=3.

The review example with 8 and 60 setup iterations proved at k=1 at
both widths. A 10 by 10 parity example changed from UNKNOWN to a proof
at k=1. The finite failing loop still needs a reachable base witness,
and a stride of two with a maximum of 14 still stops at 13 with UNKNOWN.

Follow-up issues: none.
