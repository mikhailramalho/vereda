# Checking conditional comparisons at loop headers

The post-loop expression producer in #2545 proposes each comparison on
every visit to the header. This loses two useful conditions. A program may
check the comparison only under a controlling branch, or it may establish
the relation only after one register starts changing.

For a post-loop branch whose edge dominates the comparison, reconstruct
the condition alongside the comparison from the same carried registers
and dominating inputs. For a register with a conditional update, find the
arm that keeps its old value through a PHI or select. An ordered comparison
guarding that choice suggests the postcondition on the updating arm and
the initial constant on the other. A separate detached expression keeps
the proposal out of LLVM's program use lists.

For example, in mono-crafted_9 the final equality y == x is false at
entry. When x < 500000 the loop keeps y unchanged. The pair of implications
x < 500000 implies y == 500000 and x >= 500000 implies y == x supplies the
crossing fact that makes the second implication inductive. No threshold,
increment, signedness or final relationship is prescribed by the producer.

All guarded proposals use the existing per-header proposal budget and
arrival evaluation. The base and step checks can reject each proposal,
including at a phase boundary. No assumption about phase order, loop
termination, or whether a branch is taken enters the program semantics.
The new paths apply to internal unreach-call candidates only.

I tried admitting equality guards as phase indicators. A masked low-bit
test can switch repeatedly, so a proposed initial value on one arm tends
to fail preservation. In sumt4 the extra check cost another solve after
refutation. I kept phase generation to ordered comparisons. The independent
post-loop branch rule also admits equality and Boolean guards.

## Measurements

I ran all 82 unreach-call rows in loops-crafted-1 and loop-zilu at main
b18d87c63 and on this branch. The wrapper used each task's data model,
incremental k-induction through bound three, a 30 s timeout and a 4 GiB
address-space limit. Correct verdicts rose from 55 to 56, including three
expected FALSE verdicts. Both builds timed out on five rows and had no
wrong verdicts. Only mono-crafted_9 changed, from UNKNOWN to TRUE at
bound one. The sumt4 pair took 9.85 and 9.79 s. Individual wall times
are noisy under concurrent load.

Seven alternating ILP32 pairs through bound three gave these median
inductive-step solving times, excluding compilation and the base walk.

| Program | Main | Branch | Change |
| --- | ---: | ---: | --- |
| mono-crafted_9 | 48 ms | 15 ms | UNKNOWN to TRUE |
| benchmark05_conjunctive | 19 ms | 19 ms | UNKNOWN on both |
| guarded comparison | 9 ms | 10 ms | UNKNOWN to TRUE |
| guarded phase with an offset | 42 ms | 28 ms | UNKNOWN to TRUE |

The two independent safe controls prove at bound one on ILP32 and LP64.
Negative controls check a false comparison at entry, a later activation
that violates it, and a phase crossing with the wrong initial value.

The 1813 vereda k-induction tests yielded 1804 passes and nine skips.
The two stride_exit_flat_safe runs now prove the guarded bound and were
promoted from FUTURE to CORE. Both passed on rerun, along with the native
incremental test after building its missing executable.

Follow-up issues: none
