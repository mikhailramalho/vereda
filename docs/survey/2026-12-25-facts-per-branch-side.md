# Loop facts that hold on one side of a branch

The candidate producers claim a fact for every visit of a loop header. A loop
that adds 1 below 10,000,000 and 2 from there on keeps `x % 2 == 0` only on
the second side, so no claim was inductive and the bound grew instead.

The step now also learns facts per side of a condition that can be computed
from the header's integer phis and values fixed before the loop. Each side
keeps linear equations modulo powers of two over the phis and the values they
start from, orders between operands of the function's comparisons, and the
other producers' linear claims. A state that breaks a fact weakens it. The
walker checks every learned claim, condition included, on entry and at each
back edge, like any other candidate.

The first version hung on a few tasks. Any few states satisfy some equation,
and one such as 8388097x = 511y makes a query very hard: with equations off,
two hanging tests took 0.2 and 0.4 s. Three changes removed most of these:

- Every fact must hold after an iteration from each state seen.
- Equations are over the phis and their start values, not all fixed values.
- A side's equations are rewritten with the smallest numbers, so one run gives
  x = n + 1 and not the value of an input.

Learning no longer has to wait for the other producers to fail.

On 515 loop and other reachability tasks, 40 s CPU each, correct verdicts went
from 406 to 413, with no wrong one. Gained: phases_1-1, Mono1_1-2,
mono-crafted_6, 8, 11 and 13, half, benchmark05_conjunctive, ddlm2013,
psyco_security, psyco_abp_1-3 and psyco_io_1. All 500 random loops with
branches got the right verdict.

Lost, besides one task near the limit: s3_clnt_2.BV.c.cil-1a and
s3_clnt_3.BV.c.cil-2a, whose rarely visited sides still get equations fitted
to few states; psyco_net_1, where asking for one next state takes up to 0.8 s;
and an apache-get-tag reducer task, where the added retry starts a base check
at bound 7 that takes 18 s. Claiming equations only where no comparison
excludes the state did not win these back and made egcd3-ll_unwindbound5 take
19 s instead of 0.4 s.

Not learned: odd remainders on one side only, and facts about memory cells.

Follow-up issues: none
