# Single-property queries across opposite branches (#1415)

The eight combinations from [#1384](2026-12-12-combinations-productlines.md)
dispatch on one nondeterministic integer. At bound one the square
approximation in `main1` precedes the soft-float checks in `main2`.
A proof of the square claim is unnecessary to exhibit a violation on
the other branch. Even searching for the lowest failing index after a
joint SAT answer would put that proof back in the way.

## Query rule

In incremental BMC, consider the distinct open safety violation terms
after the usual filtering. Read a leading literal from the left child of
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
matching phases still pay for both cones. No timing comparison was
attempted here.

## Verdicts

With ILP32, unreach-call, incremental BMC and k-induction, all eight
`square_{4..7}+soft_float_{1,4}-3a` tasks have expected verdict false.
Main (`d7e67cdc8`) gave no verdict on any of them within the local
six-second cutoff, all in the first base solve. The changed binary
reported FAILED on all eight at bound one through `main2` and its
assertion helper. The cutoff was external to the verifier.

The regression twins keep an unwinding check open at bound one. This
matters because a completed walk can release its term graph before
solving, leaving the detector without connective information. The
non-incremental decision procedure also has a separate search for the
lowest failing index. Neither path changes here.

At both widths the safe twin proves all three properties. The failing
twin reports the second assertion and leaves both the first assertion
and the loop cut unchecked. Main proved the first assertion before
reporting the same failure.

Follow-up issues: Measure the cost of the restricted disjunction on the benchmark box and investigate blocked queries outside resumable walks.
