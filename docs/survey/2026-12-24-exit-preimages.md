# Pulling an exit comparison back through a modular update

Part of #2247, following #2619.

## Proof obligation

An infinite run increments the counter by an odd constant on every
back edge. It must therefore visit every value of its integer type,
both before and after the increment. A nonempty set of counter values
that forces the current or next header to exit gives a contradiction.
The argument needs no progress of the tested register itself.

Form the set of possible continuation values using the actual comparison
and an independent range for the other operand. For a tested header PHI
look at its latch update exactly once. In a join or select keep only
bits forced on every incoming edge at the **same** counter values.
If an arm can skip the update, the old register stays arbitrary.
An optionally incremented counter fails the odd stride check.

Start with all counter bits unknown. Lift the complement of the
continuation region from low bits upward. For each choice of the next
counter bit, propagate the partially specified value through the existing
modular bit transfers. Exclude images incompatible with the exit region.
Where one image forces a strict superset of the required exit bits,
continue with that one. For ties or incomparable sets, take the two
extremal paths in low-bit-first order. Thus the number of expression
evaluations is linear in the counter width per update and counter.
The only successful check is disjointness of the **whole** image from
the continuation. It remains sound with unknown high bits, modular
wraparound and arbitrary values for every other operand.

This is a sufficient proof. An interior preimage may be missed, and
the existing transfer depth and unsupported operations lose information.
Failure leaves the other ranking and counterexample checks available.

## Byte-domain cross-check

Start an unsigned char x arbitrarily and add seven each trip. Cast
each expression below to unsigned char and continue on each of
`!= 37`, `!= 81`, `<= 63`, `<= 202`, `>= 11` and `<= 250`.

    x*x*x    x*x    x*6    x*3+7    x^57    (x+7)&x    x*(x-1)    x<<2

Evaluate each condition on all 256 values. The loop terminates iff
some value fails the condition. Compare with -m32 --property termination
--max-k-step 1 on main 1b0b0e1d3 and this change.

Lifting just output endpoints lost 12 proofs. A mask can hide the
low bits, and a reachable exit may lie strictly between endpoints.
Using the region kept all 20 existing proofs and all 11 reported
nontermination cases, added 13 proofs and left four UNKNOWN.
Every definite answer agreed with the enumeration.

## Nightly comparison

Use the same 211 termination tasks as the #2619 survey. Take the
symmetric difference of the solved sets on the shared tasks in
51510907550 and VeriPick SV-COMP 27. Use LLVM 23.1.6 Release,
SV-Benchmarks eb5dbd4c217 and vereda-wrapper.py --incremental-bmc
--k-induction with termination.prp, the task data model and separate
witnesses. Run eight workers with 2,400 MiB address space and five
seconds wall per case, including compilation.

All 211 outcomes matched main. Both builds proved termination-bwb/and-01
and and-assume. The revision took 0.42 and 0.52 s respectively. The other
VeriPick-only cases gave seven UNKNOWN and 132 timeouts. Of 70 Vereda-only
tasks, both had 46 proofs, 20 nontermination results and four timeouts.

Compared with the original #2619 measurements, antirez_redis_fastjson_tract
moved from 3.90 s to a timeout on both newer builds. A paired retry proved
it in 6.80 s on main and 6.99 s here. Both timed out in the solver on
arc-rimi at 45 s under load. The short screen does not predict a score
increase.

The separate sweeps had different loads. Median wall time on the 68
solved tasks went from 0.42 to 0.52 s. Running those tasks side by
side with four workers per build and a 20 s cap kept all verdicts.
Median wall time was 0.570 s on main and 0.545 s here. Total wall
times summed over tasks were 45.53 and 44.99 s.

## Regression controls

The translated mask, common conditional exit, masked even product
and cubic equality changed from UNKNOWN on both #2619 and main to
TRUE at bound one on both ILP32 and LP64. An even stride and a
skippable update still allow nontermination. Opposite masks on the
two arms can perpetually preserve a nonzero bit and remain UNKNOWN.
The full vereda/termination_ suite passed 939 runs with 59 expected
FUTURE skips and no failures.

Follow-up issues: #2247
