# Single-property queries across opposite branches (#1415)

The eight combinations from [#1384](2026-12-12-combinations-productlines.md)
dispatch on one nondeterministic integer. At bound one the square
approximation in `main1` precedes the soft-float checks in `main2`.
Waiting for the square proof prevents the solver from finding a bug
in the other branch. Even searching for the lowest failing index after
a joint SAT answer puts that proof back in the way.

## What the reviews exposed

A joint query alone forces the solver to encode both branches. The
earlier general OR experiment made `23_picosat-846_01` 2.5 times slower
and used 1.9 times the memory. It also hurt UNSAT cases like
`lib_strtok`. Restricting the OR to opposite branches still lost
`big3_false`, where the first assertion fails for `y == 5` and the
second branch contains three chains of 200 dependent 64-bit products.

Asking a prefix of symbol-to-constant equalities and disequalities
individually recovered that example. The next review showed the same
loss for ranges, computed values and symbolic array reads. The form
of the first claim cannot tell us whether its solver call will finish.

## Two independent queries

The primary solver asks each distinct group in walk order exactly as
in sequential mode, including the usual splitting of joined failures.
It retains its learned clauses and ordinary incremental state across
bounds. The additional search only runs in single-property incremental
BMC when the walk can resume (an open unwinding claim) or with
`--incremental-solver`. A completed walk can release the term graph
even with that flag. The regression tests use `--no-summarize-array-loops`
to keep their countdown loop open at bound one.

The guard traversal follows the left child of a conjunction, where
the walker puts the parent guard. At a disjunction it retains a
leading literal only if both children agree. By induction, every
violation implies its leading literal. If those literals are exactly
a predicate and its negation, a copy of the current solver can look
for a counterexample across both branches. The query ORs the original
violations under all current background constraints. Shared data is
allowed. Unwinding stays in its own later phase.

A synchronous fallback on UNKNOWN cannot help when the first query
never returns. For Bitwuzla the driver permits one forked search in
the single-threaded base process, excluding parallel induction.
The child waits until the primary solver polls for termination inside
an outstanding query. This orders the first individual assumption
before the OR without a time limit, work budget or claim classifier.
The parent keeps solving individual groups while the child searches.

Only a SAT model with an identifiable true disjunct can request
cancellation. The parent must accept the offer before the child prints
a trace or writes a witness. The child uses its own model and the usual
trace selection, then reports the selected check index. The parent
keeps completed individual proofs and leaves unresolved groups
unchecked. An unsuccessful auxiliary search never discharges a claim.
If the child stops the parent but fails to deliver a check index,
the parent disables the callback and retries the interrupted assumption,
including the exact path when a claim was split.
If the ordinary solver finishes first, the parent stops and reaps the
child. Resource failure at startup leaves sequential solving in place.

This preserves the primary query order but costs a process and
copy-on-write memory. Under BenchExec, both processes share one cgroup
memory limit. The child's private solver memory adds to the parent's
usage and can exhaust that limit.
A backend that never polls cannot be interrupted this way. Other
backends, parallel induction and the separate non-incremental search
retain individual or existing non-incremental behavior.

## Regression checks

The solver unit test inspects the first assumption and checks the
whole individual sequence when background constraints exclude that
first violation. The C regressions exercise the range, guarded
array lookup, equality and prime-factorization cases at both widths.
The safe twin must discharge all three properties. In the failing
twin the first assertion can be marked passed only if its own proof
finished before the second assertion was reported.

All nine second-review examples reached the 120-second external
cutoff on the equality-prefix version at both widths. The revised
runs reported the first assertion in 0.235–0.328 seconds. The seven
earlier examples retained FAILED at both widths with and without
induction. The four that need the joint search took 0.181–0.232
seconds including compilation. All eight original square combinations
reported the violation through `main2` at bound one.

Follow-up issues: Measure the process and memory cost on the benchmark box and investigate blocked queries outside resumable Bitwuzla walks.
