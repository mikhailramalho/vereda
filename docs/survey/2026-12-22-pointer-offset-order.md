# Compare offsets inside a nonwrapping object

The csmith04 entry in #2311 grew from 0.87 to 3.13 seconds between
Tests runs 49624236491 and 51153171423. Walking took 0.051 and
0.067 seconds respectively. Solving grew from 0.321 to 1.913 seconds.
This drift accumulated over several changes. The solver took 0.382
seconds immediately before #2229, 0.528 after it, 0.927 just before
#2324 and 1.528 after it.

At bound 16, the failure in func_50 follows two assertion checks.
Both depend on ordering pointers within global arrays. Each offset
is known but comparison of the numeric addresses still depends on
the solver proving that base plus offset does not wrap. The deferred
order must recheck the earlier assertions in exact order before
reporting the failing relational comparison. A trace on 0bfedf554
showed 9,486 deferred stack pairs per validation. Sharing one solver
between the two exact checks retained most of that cost.

The allocation layout already requires base plus size to fit when
the object exists. For unsigned ordering of two offsets from zero
through size inclusive, addition of that base preserves order.
Use the existing range analysis to compare each offset's upper bound
with the lower bound of the object's extent. Require one concrete
object that exists unconditionally and keep its layout effects.
Retain numeric addresses for decoded integer addresses, symbolic
owners, optional allocations, offsets that could wrap and signed
comparisons. A range can cross the sign boundary without wrapping.

Three paired Release runs on CPUs 18–19 compared acb065cbd with this
change, using the regression flags and VEREDA_TRACE_QUERIES. Median
verifier time fell from 2.702 to 0.905 seconds. Solver time at bound
16 fell from 2.186 to 0.444 seconds, peak memory from 181 to 117 MB,
and elapsed time including compilation from 4.01 to 2.20 seconds.
Both builds reported func_50.same-object-violation.1 on line 2320 at
bound 16. The two earlier assertions now fold away during the walk.

The memory tests cover a bounded symbolic offset, one past the end,
different owners, a conditional allocation, null and wrapping offsets
at 32 and 64 bits. The two IR regressions require counterexamples
for a signed comparison across the sign boundary and an unsigned
comparison with a negative displacement.

Follow-up issues: #2311.
