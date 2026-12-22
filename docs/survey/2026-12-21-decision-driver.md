# One decision driver for both solver modes

The two entry points in solver.cpp used to run separate copies of the
phase loop. A change to the priority of unsupported coverage over bound
cuts, for example, needed the same edit in two places.

DecisionDriver owns the status vector and the indices proved only with
the retractable chain order. Both modes try program assertions, unsupported
coverage and bound cuts in that order. A bound cut can advance incremental
BMC without certifying earlier conditional proofs. For another failure the
driver rechecks earlier conditional proofs and restores the failing model
in exact order. If either query disagrees or is inconclusive, it restarts
all phases in exact order.

The two query strategies keep different lifetimes. The assumption path
can reuse expressions and the live solver for individual checks, fallback
and a joint counterexample search. The asserted path renews the solver
before another disjunction and groups the remaining indices after renewal.
It keeps its first-claim probe and prefix search. Each batch of failures
shares one model and reports in index order. An asserted query that skips
a constant unwinding model also skips its callback.

## Validation

Against 4b0b214ee the driver removes 116 net lines from solver.cpp.
Extending solver_verdicts to check callbacks, ordering, statuses and solver
use in single and multi-property modes leaves a net reduction of 100 lines
across code and tests. The expanded test passed when linked against either
version of solver.cpp. All 109 focused CTest cases passed, including solver
fault injection, first-claim probes, chain order, replay and multi-property
counterexamples.

For differential checks I ran 25 configurations each with
`--incremental-solver` and `--fresh-solver` on the original and refactored
Release builds with LLVM 23.1.6 and Bitwuzla. I compared exit codes, query
traces from `VEREDA_TRACE_QUERIES=1`, property results and complete
counterexamples after removing timings, peak memory and temporary load
paths. The six witness pairs also matched after excluding UUIDs and
creation timestamps.

Of 50 pairs, 49 finished with matching output (37 failures, 10 successes
and two unsupported-input UNKNOWNs). Both binaries reached the external
90-second test cap on solver_prime_branch_false with the fresh solver
forced. Both reported the expected failure with the incremental solver.

Follow-up issues: none
