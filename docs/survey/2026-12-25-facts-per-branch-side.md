# Loop facts that hold on one side of a branch

The candidate producers claim a fact for every visit of a loop header. A loop
that adds 1 below 10,000,000 and 2 from there on keeps `x % 2 == 0` only on
the second side, so no claim was inductive and the bound grew instead.

The step now also learns facts per side of a condition. A condition counts
when it can be computed from the header's integer phis and values fixed before
the loop, without memory reads or operations that can be undefined. Each side,
and the header as a whole, keeps linear equations modulo powers of two, orders
between the operands of the function's comparisons, and the linear claims of
the other producers. A state that breaks a fact weakens it on the side the
state is on. A fact is claimed only when it excludes a state that breaks the
property or another claim. With c conditions, n values and p comparisons there
are at most (2c + 1)(n + O(p)) facts, and each only gets weaker, so learning
ends without a count.

The learned claims are guesses. The walker checks each, condition included, on
entry and at every back edge, like any other candidate.

On 515 loop and other reachability tasks, 40 s CPU each, correct verdicts went
from 400 to 409, with no wrong one, and time on tasks both solve stayed at
525 s. Gained: phases_1-1, Mono1_1-2, mono-crafted_6, 8, 11 and 13, half,
benchmark05_conjunctive, ddlm2013, psyco_security, psyco_abp_1-3, psyco_io_1
and one within a few seconds of the limit. Lost to the limit, all while
learning or after it: s3_clnt_2.BV.c.cil-1a, s3_clnt_3.BV.c.cil-2a,
psyco_net_1 and an apache-get-tag reducer task.

Of 500 random loops with branches, labelled by running every input, 498 got
the right verdict and two none. Of 76 induction proofs, 12 kept a claim with a
condition.

Learning runs only if the step is still blocked after the other producers'
claims. That order matters. Learning along with them scored 411, but
kinduction_postloop_sum and kinduction_decreasing_accumulator_false, solved in
under a second, then ran out of time: an equation fitted to a few states, such
as 8388097x = 511y, can make one query very hard. Learning last avoids this
only where another producer succeeds. Asking for every fact at once and then
dropping the implied ones lost nine tasks.

Not learned: remainders by odd numbers on one side only, and facts about
memory cells. nested_delay_nd stays unproved.

Follow-up issues: none
