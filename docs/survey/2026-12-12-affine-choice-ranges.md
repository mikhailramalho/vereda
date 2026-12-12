# Scalar range checks during affine retries (#1679)

## Reproduction

On `Problem05_label40+token_ring.01.cil-1`, the ECA step has 21 checks.
Main reaches an inconclusive result at depth one. The base prefix rules
out 177 of 179 extra candidates. Both remaining claims concern the flat
ECA header, namely `a15 - a25 in [0,2)` and its reverse. The new walk
has 23 checks. Main is still solving this step at 60 seconds. The same
two proposals survive on label41 with ring 02. The nested-loop exclusion
from #1669 is working as intended here.

The query trace in the #1669 survey identified the first expensive scalar
as `a9 in [16,19)`. In the label40 source, a9 starts at 18 and all
assignments write 16, 17 or 18. However, just reading literal stores
doesn't prove a claim about a step starting with arbitrary memory.
A path can also carry a previous value through a merge. Reusing a result
after a candidate drop would require tracking the hypotheses under which
the earlier check held.

## Exact simplification

For a machine-width interval R let P(x) be the existing unsigned test
`(x - lower) < (upper - lower)`, with subtraction at that width and a
separate full-set case. For every guard g,

    P(ite(g, x, y)) = ite(g, P(x), P(y)).

Apply this identity bottom up to the choice nodes of the value being
tested. Each literal is now checked directly, so a whole subtree of
in-range literals disappears even if its guards depend on the entire
transition. A symbolic leaf still uses P. A bad literal still contributes
its exact path to failure. The worklist and local memo table evaluate
each distinct node once per interval, without recursive descent or a
cross-query cache. No choice is distributed through an arithmetic operator.

The walk and the base-prefix screen use the same predicate. Entry guards,
hypothesis checks, drops, the affine family, safety queries and proof
requirements stay in place. The optimization changes the expression for
a check, so a retry can still issue the check.

## Scope

The nested case needs a separate mechanism. The current relational
producer follows carried phis and selected exit bounds. Pairing two
mutable global cells at a header does not relate their incoming values
to each guarded exit, including a bypass or an exit in a callee. A new
producer would need to represent those values, check the relation on
each transition and justify its use by the enclosing step. Simply
enabling the old pairs would reintroduce the #1669 workload.

The finite producer still uses simple whole-cell accesses and bounded
constant vocabularies and writer sets. An unbounded counter needs a source
of relational bounds independent of these literal endpoints. An escaped
or aggregate cell needs a description of overlapping writes and call
effects before a relation can be transported across them. None of these
extensions follows from rewriting an already encoded value.
