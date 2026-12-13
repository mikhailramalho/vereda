# Single-property queries across opposite branches (#1415)

The eight combinations from [#1384](2026-12-12-combinations-productlines.md)
dispatch on one nondeterministic integer. At bound one the square
approximation in `main1` precedes the soft-float checks in `main2`.
A proof of the square claim is unnecessary to exhibit a violation on
the other branch. Even searching for the lowest failing index after a
joint SAT answer would put that proof back in the way.

## Query rule

This rule only runs in single-property incremental BMC when the walk
can resume (an open unwinding claim) or with `--incremental-solver`.
It also needs the term graph. A completed walk can release that graph,
even with an explicit incremental solver. The regression tests use
`--no-summarize-array-loops` to keep their countdown loop open at bound
one. Otherwise summarization can finish the walk before the first query.

After filtering and deduplication, ask the initial sequence of input
comparisons individually in walk order. Each such violation must be a
conjunction of equalities or disequalities between bit-vector symbols
and constants. This is a syntactic check over the entire conjunction.
The solver still checks it under all background constraints. SAT gives
a counterexample, UNSAT discharges just that group, and UNKNOWN keeps
the usual individual-query behavior. Stop taking individual groups at
the first violation term outside this fragment.

For the remaining groups, read a leading literal from the left child of
a conjunction, since the walker extends guards with the parent on the
left. At a disjunction retain it only if both children agree. Treat
other terms as opaque. Each term implies its leading literal by induction
on these rules. The iterative traversal shares results across the DAG.

If the literals are exactly a predicate and its negation, the claims
partition into two mutually exclusive sets. Ask the existing balanced OR
of all their original violations under one assumption. This preserves
every background constraint, including any shared inputs. It requires
neither independence of data nor an estimate of solver difficulty.

* UNSAT proves every disjunct impossible under the current constraints.
* SAT needs only one true disjunct. Use the first true group in this
  model and the existing trace selection. A different execution could
  violate an earlier group, so leave unproved groups unchecked.
* UNKNOWN or a model without an identifiable true group falls back to
  individual queries. Unwinding stays in its own later phase.

The rule is sufficient and deliberately incomplete. Common prefixes,
joins that lose the literal, and unrelated claims can prevent a match.
The solver can still struggle with a joint formula. The earlier general
OR experiment made `23_picosat-846_01` 2.5 times slower and used 1.9
times the memory, and hurt UNSAT cases such as `lib_strtok`. The new
rule leaves sequential queries in place outside the partition, but
matching phases still pay for both cones.

## Review regression (#1740)

The first version joined even a branch that only requires a nonzero
selector and `y == 5` with three chains of 200 dependent 64-bit
multiplications on the other branch. That lost a counterexample on
`big3_false`. With the input comparisons checked first, the solver sees
the same first assumption as in sequential mode and never bit-blasts
the chains for that witness. Conversely, the first branch of
`solver_prime_branch_false` tests a product against a prime. Joining
the branches there lets the solver find `y == 5` without proving the
prime has no nontrivial factors. No runtime measurement selects a query.

The reviewed binary reached the external 120-second limit on all four
`big3_false` runs (32 and 64 bits, with and without k-induction).
The fix reported the first assertion in all four configurations.
`q1_false`, `r3_false`, `q3_false` and `n1_false` retained FAILED in
all 16 configurations. A solver test also checks the identity of the
first assumption and the fallback to the remaining disjunction when
a background constraint rules that assumption out.

## Verdicts

With ILP32, unreach-call, incremental BMC and k-induction, all eight
`square_{4..7}+soft_float_{1,4}-3a` tasks have expected verdict false.
Main (`d7e67cdc8`) gave no verdict on any of them within the local
six-second cutoff, all in the first base solve. The changed binary
reported FAILED on all eight at bound one through `main2` and its
assertion helper. The cutoff was external to the verifier.

At both widths the safe twin proves all three properties. The failing
twin reports the second assertion and leaves both the first assertion
and the loop cut unchecked. Main proved the first assertion before
reporting the same failure.

Follow-up issues: Measure the cost of the restricted disjunction on the benchmark box and investigate blocked queries outside resumable walks.
