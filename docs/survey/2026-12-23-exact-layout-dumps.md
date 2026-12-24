# Keeping the live address order across an SMT dump

The base and inductive dump paths released the deferred chain order and
flushed lazy stack separations before opening their temporary solver scope.
The pop could not restore the free-order queue or its callback. A diagnostic
run of github_939 entered a third traced assumption query and reached a
180 s measurement timeout. Without dumping it reported the expected null
dereference in 4.13 s.

I isolated the mutation in a disposable driver on d17259f44. Flushing
separations, pushing the grouped check, serializing it and popping took
0.41 s of solving and preserved the two original assumption queries.
Releasing the deferred order alone entered the third query and timed out
at 24 s. Both experiments observed the same deferred order after the walk.

The shared dump scope now supplies pending layout constraints and unresolved
stack separations directly to the backend. It expands a copy of the queued
free-order ranges, including the negation of the optional chain literal.
The immutable sorted runs remain shared. These assertions cannot enter the
renewal log and popping this scope cannot invalidate refinements from an
enclosing scope. The inductive dump still constrains abstract division and
both paths constrain floating-point definitions after building the query.

## Measurements

Release build, LLVM 23, Bitwuzla 0.11.1. The following times are in seconds
on a shared machine. Used the github_939 regression flags with
VEREDA_TRACE_QUERIES=1 and a dump directory for --dump-smt-too.

| Version | Solving, three runs | Median total | Assumption queries |
|---|---|---:|---:|
| d17259f44 normal | 0.373, 0.385, 0.397 | 3.793 | 2 |
| Changed normal | 0.419, 0.402, 0.389 | 4.045 | 2 |
| Changed with dump | 0.390, 0.409, 0.399 | 4.411 | 2 |

All nine runs reported the same failure. Another clean-main dump timed out
in query 3 at 20 s. Comparing that script with the new one, moving the push
was the only text change. All 226 assertions and 7,342 definitions matched.
The github_1068 dumps at bounds 1, 2, 4 and 8 also matched apart from scope
placement and both runs ended UNKNOWN at the configured bound.

Compared five pointer relations and an induction example at -m32 and -m64
on clean main and here, each with no dump, --dump-smt-only and --dump-smt-too.
Fresh Bitwuzla instances parsed and checked all 36 standalone queries per
build. Every result agreed (20 SAT and 16 UNSAT), including base and step
queries. A folded object-distinctness check now also includes the delayed
layout constraints. It remains UNSAT. The verifier verdicts matched in
every case. A SAT dump can include an unwinding claim and does not by itself
indicate a C failure.

Native regressions independently solve the dumped scripts and then exercise
the original solver before and after rollback. The focused CTest selection
passed 172 tests with one existing skip.

Follow-up issues: none
