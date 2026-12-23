# Project post-loop comparisons over registers and fixed cells

At 37c5ddac8 a comparison involving two registers could be checked as an
invariant. Moving one register into a fixed array element lost the proposal.
The separate reload producer handled just a single cell against a constant.

Project the guard and comparison together at the carried register's header.
Without a carried register, use the nearest exited header dominating the
comparison with a subsequent reload. Keep values saved before the header
as SSA inputs, even if their source cells have changed. For a simple reload
after the loop, replay only a fixed address in initialized global storage
or a frame-private stack slot. Evaluate dependencies once in order.
A direct integer register comparison against a constant still uses a range.

The existing arrival evaluator checks readability, alignment and initialization
in the snapshot. Invalid evidence refutes the candidate. The unreach-call
retry still checks initiation and preservation, including any guard. A
cell-bearing implication consumes both existing per-header allowances.
The inactive register equality has no read and consumes only a guard slot.

## Paired measurements

Both GCC Release builds used LLVM 23, incremental k-induction and unreach-call
on CPUs 20–29. For each of kinduction_postloop_relation and
kinduction_postloop_sum, move x, y or both into element 1 of separate
two-element global arrays. A nondeterministically indexed initialization
before the original assignments keeps the arrays in memory. Repeat for
kinduction_guarded_comparison with x, active or both x and y in memory.
Run each variant with -m32 and -m64 through bound three.

All 18 mixed cases went from UNKNOWN to TRUE at bound one. All six
register controls still proved at one. The committed tests also cover a
saved load, a guarded wrapping sum across a stack slot and a register,
and a later alias write that invalidates the proposed relation. Both
positive tests went from UNKNOWN to TRUE at one on both widths. The
alias twin reported FAILED through bound eight. Separate probes with a
dynamic index or volatile reload still proposed just the loop counter.
Bad initialization and a late invalid update both still reported FAILED.

On all 82 unreach-call rows in loops-crafted-1 and loop-zilu, using the YAML
data models through bound three with 30 seconds and 4 GiB per measurement,
both builds gave 54 correct TRUE and three correct FALSE verdicts, 21
UNKNOWN answers and four timeouts. No verdict or candidate count changed.
Summed wall time including timeouts was 186.16 and 186.40 seconds.

An LP64 stress case checks a cell plus a register against 200 or 800
distinct constants after the loop. Both sizes proposed 32 cell claims
and one counter on this branch. At bound one, wall time for 200 comparisons
was 0.31 seconds on both builds. At 800 it went from 0.51 to 0.61 seconds.
Both builds returned UNKNOWN at this bound. These are single runs on a
shared host.

Follow-up issues: none
