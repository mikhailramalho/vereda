# MemSafety candidate disjunctions do not justify a new fold (#653)

Recorded 2026-12-02. Diagnostic only; no production change adopted.

## Method

The decided-guards diagnostic was merged with main dad0d6b2. The census
uses sv-benchmarks f3feef51, valid-memsafety, incremental BMC, LLVM 23.1.6,
camada 0.26 and RelWithDebInfo. Its 999 unique tasks comprise 71 Arrays,
352 Heap, 134 LinkedLists and the existing 442-task Juliet tenth sample.
Each task has a 60-second CPU limit and a 4-GiB address-space limit.
Forty workers run on logical CPUs 20–39 and 60–79. These are diagnostic
runs with additional solver queries, not production timing comparisons.

The first census printed the shorter operand of conjunction-shaped
claims. That can conceal the candidate disjunction, so its counts are
preliminary. The completed second census prints full claims and examines
Boolean subterms of claims the diagnostic solver proves safe.

The read-only classifier visits at most 128 Boolean DAG nodes per claim.
An OR is a membership candidate only when its leaves are constant
bitvector equalities, found within 32 nodes. It checks operand identity:
matching printed shapes alone do not establish that the equalities refer
to the same value. A second 32-state walk enumerates a conservative value
set through choices, extracts and concatenations whose relevant slice is
contained within one operand. Widths above 128 bits, other operations,
and exhausted budgets are unknown. Choice guards are ignored, so the set
is an over-approximation; partial coverage does not prove a missed fold.
A diagnostic-only unit probe checks covered, disjoint, partial, unknown
and mixed-operand examples, and asks Bitwuzla to verify the covered and
disjoint examples.

## Completed full-check census

All 999 tasks finish: 530 return SUCCESSFUL, 220 FAILED, 248 reach the
CPU limit, and one returns UNKNOWN. These are verifier outcomes, not a
comparison with the task expectations or a count of correct verdicts.
Total diagnostic CPU is 15,399.3 seconds. The solver proves 240,997
non-folded claim occurrences safe in 509 tasks. There are also 2,520
branch-side-dead occurrences in 208 tasks. Counts depend on progress
within the limit and do not establish a performance improvement.

| Equality-set classification | Occurrences | Tasks |
| --- | ---: | ---: |
| Complete coverage | 83 | 5 |
| Disjoint from enumerated values | 0 | 0 |
| Partial coverage | 2,899 | 102 |
| Unknown value set or budget exhaustion | 83,552 | 205 |
| Different equality operands | 67 | 8 |

These count candidate subexpressions, not distinct claims: one claim may
contain multiple candidate sets. Eighty complete-coverage occurrences
come from lockfree-3.0 through lockfree-3.3, twenty per task across
FreeOffset, DoubleFree, UseAfterFree and InvalidFree checks. The remaining
three occur in HeapArrayBounds checks in forester-heap/sll-buckets-1.
All five tasks time out. Coverage makes the membership subexpression
true; it does not by itself prove the enclosing claim false.

## Decision

Do not add equality-set coverage to the production constructors on this
evidence. A complete-set pattern recurring across many tasks is absent
within the bounded classifier; the observed opportunities are confined
to five tasks, with repeated checks accounting for most occurrences.
Unknown cases are not evidence that no coverage exists, but supporting
loads, arbitrary expressions or contextual correlations would exceed
this experiment. Array bounds and lifetime conditions still dominate
the safe claims.

Together with the reverse-spine experiment showing no measured gain and
the neutral constant-equality guard experiment, this completes the
investigation of the remaining connective patterns in #653 without a
production winner. Close #653 as a completed investigation with no
further work planned. The diagnostic still finds missed connective
decisions, including SAT-level combinations deliberately left to the
solver. No code PR is warranted by these results.

Investigation: #653; no additional follow-up work is planned.
