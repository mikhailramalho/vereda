# What the Boolean leaf pattern means in the decided-guards sweep

Recorded 2026-12-01. Investigation of #651, without a production fix.

## Diagnosis

The V pattern does not necessarily mean a nondeterministic Boolean symbol.
Terms::pattern prints V for a solver term absent from Terms' node table.
Native floating comparisons are built directly through camada and have
no such node. Their native operators were hidden by this pattern.

For this diagnosis a one-off patch to the investigation logger made each
decided V row record the native SMT operator and expression, the LLVM
condition and source location, which side is dead, positive and negative
root facts, both forms after Encoder::assuming, whether direct FCmp operands
have the same encoded value handle, and the left operand's floating fact.
Since then the investigation branch (5d17c8a0) names native floating-point
comparisons in its patterns (fp.eq, fp.lt, ...), keeping V for symbols, so
later sweeps do not take them for Boolean leaves.

The baseline is origin/main 26d79d51, with LLVM 23.1.6 and camada 0.26.
The investigation branch was merged with this main in the private diagnostic
worktree. Fixtures are sv-benchmarks f3feef51.

Selected the three requested tasks, the remaining highest-count hardness
tasks up to 24, and 16 additional tasks sampled with seed 651. Their original
60-second sweep logs contain 1,730 V occurrences. A preliminary detailed
pass used 30 seconds per task. The final classified pass used an immutable
logging binary, 20 seconds CPU and 6 GiB per task, 16 jobs, on all 40 tasks.
The shorter limit and added diagnostic work change how far execution gets;
these counts must not be interpreted as performance improvements.

The final pass classified 1,326 decided V occurrences:

| native operator | occurrences |
| --- | ---: |
| fp.eq | 1,026 |
| fp.lt | 279 |
| fp.geq | 18 |
| fp.gt | 3 |

All are native floating predicates. No sampled V term has a symbol,
array-read or integer-comparison SMT operator. 1,297 conditions originate
at FCmp instructions; 29 originate at ICmp wrappers whose encoded result
is a native FP predicate.

| direct FCmp group | occurrences | solver s | dead branch |
| --- | ---: | ---: | --- |
| fp.eq, identical encoded operands | 486 | 16.7 | false |
| fp.lt, identical encoded operands | 227 | 8.9 | true |
| other direct floating comparisons | 584 | 34.0 | varies |
| predicates surfaced through ICmp wrappers | 29 | 1.4 | varies |

Of the 61.0 solver seconds these queries took, the identical-operand cases
(#654) are 42% and the other direct comparisons (#655, #656 and what stays
solver-derived) 56%.

Of the identical-operand equality cases, 479 have floating facts that still
permit NaN and seven have facts excluding NaN. For identical-operand strict
order, 217 permit NaN and ten exclude it. Both operands being identical is
measured by Encoder::value handles; different handles can still represent
aliases after floating conversion or solver reasoning. The 584 remaining
direct cases are not claimed to share one rewrite.

The requested tasks contributed:

| task | fp.eq | fp.lt |
| --- | ---: | ---: |
| hardness_fillercode_filler_pe_ci_file-74 | 40 | 30 |
| hardness_wrappers_normal_file-29 | 23 | 31 |
| hardness_operatoramount_amount10_file-16 | 51 | 0 |

For every one of the 1,326 occurrences, both the positive and negative
root facts were unknown, and Encoder::assuming left both c and !c unknown.
There is no observed known-negative/unknown-positive fact asymmetry. The
sweep's aggregate V versus Not(V) change compares different predicate
shapes and cannot establish such an asymmetry. MaxExcluded is an integer
fact cap and does not explain these native floating predicates.

## Independently reproduced gaps

The diagnosis separates into several causes, so the brief's stop rule
applies. No production implementation is made on this branch.

### Reflexive native comparisons: #654

The walker can make different LLVM operands identical after a copy. A
minimal program copies one nondeterministic double into globals a and b,
then calls reach_error when a < b. Main's dump retains one check asserting
fp.lt(x,x), although ordered strict self-comparison is false even for NaN.

With x >= 0 assumed first, a != b also retains one contradictory check.
Without this assumption, a != b correctly reports FAILED: a NaN makes it
true. Therefore the proposed rewrite must use !isNaN(x) for ordered self
equality/non-strict order, and IEEE-correct results for all other predicates,
never unconditional floating reflexivity. Match encoded operands, not just
LLVM Values, and reuse existing NaN fact metadata. Track in #654.

### Common non-NaN facts from disjunctions: #655

A separate minimal program assumes
(x >= -10 && x <= -1) || (x >= 1 && x <= 10), then calls reach_error if
__builtin_isnan(x). Main retains one check, and normal solving reports
SUCCESSFUL. Replacing the disjunction with x >= 0 produces zero checks.
This isolates the disjunctive fact loss without relying on reflexive
comparison folding. The hardness sources use similar validation filters.

A bounded common-fact join for floating alternatives could retain non-NaN
information, then potentially interval hulls. It must keep NaN when a
negated ordered comparison permits it, and must not propagate a fact that
holds on only one alternative or sibling path. Integer disjunction work
in #547 does not cover FloatBounds. Track the floating gap in #655.

### Comparisons through floating choices: #656

A third program computes minimum(x,y) with the conditional x < y ? x : y,
then calls reach_error if that result is greater than x. Main keeps one
check and normal solving reports SUCCESSFUL. This remains safe for NaNs,
zeros and infinities. The real trace from
hardness_fillercode_filler_pe_co_file-65 contains native comparisons of
conditional values and arithmetic expressions, rather than identical
stored operand handles. Other examples reconstruct FP values from choices
of their stored bit patterns.

Investigate bounded comparison transfer through choices or per-arm
reasoning in the encoder. The minimum example does not justify assuming
that an arbitrary minimum is strictly smaller than either operand.
Additional state and arithmetic relations can remain solver-derived; the
whole 584-case group is not assigned to one proposed rewrite. Track in #656.

## Scope and validation

Each of the three issues was filed only after reproducing its gap on main,
and holds its reproduction program. #651's premise, that the path settles
Not(V) but not V, came from reading the old pattern as a Boolean leaf; the
issue closes with this entry, its work moving to #654, #655 and #656.
The shared w569b worktree and the original sweep logs were read only.

No production code changes, regression suite run or 200-task before/after
performance comparison are claimed. Those steps were conditional on a local
fix in the brief; its explicit instruction for a diagnosis with multiple
causes is to stop and propose separate fixes. The build of current main and
the extended diagnostic build succeeded, and the minimal runs above completed.
The neural-network and other non-hardness directories are not classified by
this sample.

Follow-up issues: #654, #655, #656.
