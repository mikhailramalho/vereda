# Finite pointer choices and membership proofs

Issue #1545 follows #1546's unlimited direct-base chain conversion. The baseline
is a binary built from the unmodified checkout (86be83bc). Times are local
guides, not benchmark box results; no measurement timed out. The probes declare
n structs, choose one of their addresses through n nondet `if`s (as `uintptr_t`,
or as a pointer for the direct twin), and make eight such independent choices
over symbolic field values. The false twin omits g0 from the first assertion's
permitted values.

## What grows

SMT-only dumps at 16 and 32 arms show a *linear*, shared value chain per read:
`v = ite(c15, b15, ite(c14, b14, ... b0))`. The property is the negation of
`v == b0 || ... || v == b15`. Each comparison references that same value term;
there is no quadratic textual expansion or repeated address range search.

| SMT operator or component | 16 arms | 32 arms |
| --- | ---: | ---: |
| Value ite nodes, eight reads | 120 | 248 |
| Membership equalities, eight reads | 128 | 256 |
| Choice condition equalities | 120 | 248 |
| Base alignment equalities | 16 | 32 |
| All equalities | 264 | 536 |
| Layout ordering comparisons | 16 | 32 |
| Base subtraction, select, store | 0 | 0 |

Layout orders adjacent bases and checks alignment and nonwrapping sizes once
per object. It does not assert all pairs of distinct addresses. Address-to-object
equalities have already folded away. The difficult refutation is the symbolic
multiplexer value being unequal to *all* its symbolic leaves. The SAT solver
must relate the leaf equalities to the choice guards; the linear formula alone
does not make that proof linear. The false case can instead select an omitted
leaf and choose distinct values.

The direct-pointer twin also has nested ites and is not fast. A field GEP leaves
the object ID projected from the pointer choice, with constant offset four.
The old whole-choice read misses this shape. At 16 arms its dump contains 240
ites, 368 equalities, 32 selects and four stores: an ID choice followed by value
dispatch, including an array-backed default. It has no exposed-base layout
constraints. Its 64-arm safe proof takes 53.094 seconds of solving, so removing
address layout is not sufficient. Projecting an object choice with a constant
offset now lets the same exact known-byte read handle this shape.

## Encoding experiments and implemented reduction

Two exact alternatives replaced the known-value chain with a single select
from an immutable value table: first keyed by the selected constant pointer,
then by a compact selector rebuilt with the original choice guards. The 64-arm
integer safe probe took 5.876 and 5.763 seconds total, respectively, versus
13.948 seconds before. Compact selectors plus object projection reduced the
direct twin to 3.578 seconds. These alternatives were not retained: the value
membership refutation remains unnecessarily expensive.

The implemented term fold recognizes a finite-domain contradiction in `land`.
For a new inequality against an ite value, it collects simultaneous exclusions
from conjuncts only. It then walks the value DAG: every branch must end at an
excluded term, or at an excluded subtree. If all branches are covered, the
conjunction is false. Either equality operand may be the choice. Traversals
are iterative and memoized within each query, without size or depth cutoffs.
No comparison is distributed across all arms. The existing linear value term
is retained; complete membership checks fold before reaching the solver.

This is exact even when leaves are symbolic or equal to each other: whichever
branch is selected yields one excluded value. Unknown leaves, incomplete sets,
disjunctions of exclusions, or transformed expressions without identical terms
do not establish coverage and retain ordinary solving. Pointer checks and all
other program checks remain in their normal paths. The false probes still reach
the solver and are decided. No sampling, solver limits, or verdict shortcuts
are used. Each coverage query costs linear DAG and guard traversal; repeated
queries while a guard grows can still take quadratic walker work, rather than
expanding the solver formula. The measured 128-arm walk remains below a second.

## Before and after

Cells are walk seconds / solve seconds / peak MB reported by Vereda. Safe rows
are SUCCESSFUL before and after; false rows are FAILED before and after.

| Arms | Twin | Before | After |
| ---: | --- | --- | --- |
| 16 | safe | 0.015 / 1.654 / 74 | 0.034 / 0.000 / 40 |
| 16 | false | 0.014 / 0.955 / 74 | 0.016 / 0.025 / 44 |
| 32 | safe | 0.046 / 5.206 / 103 | 0.054 / 0.000 / 44 |
| 32 | false | 0.047 / 4.050 / 96 | 0.110 / 0.143 / 49 |
| 64 | safe | 0.134 / 13.785 / 170 | 0.185 / 0.000 / 50 |
| 64 | false | 0.139 / 6.448 / 170 | 0.314 / 0.276 / 66 |
| 128 | safe | 0.336 / 78.908 / 277 | 0.374 / 0.000 / 56 |
| 128 | false | 0.342 / 9.389 / 299 | 0.416 / 1.142 / 95 |

The committed-format 64-arm fixtures independently give these results:

| Fixture | Before | After |
| --- | --- | --- |
| mem_uintptr_choice_safe | 0.137 / 14.101 / 170 | 0.144 / 0.000 / 48 |
| mem_uintptr_choice_false | 0.135 / 6.353 / 170 | 0.139 / 0.225 / 67 |
| mem_pointer_choice_safe | 0.290 / 53.094 / 268 | 0.115 / 0.000 / 43 |
| mem_pointer_choice_false | 0.296 / 7.421 / 230 | 0.112 / 0.068 / 46 |

Fresh control runs, with no build running, retain all verdicts and show no
material slowdown. S means SUCCESSFUL; F means FAILED.

| Existing regression | Verdict | Before | After |
| --- | --- | --- | --- |
| mem_uintptr_table_safe | S | 0.001 / 0.007 / 39 | 0.001 / 0.006 / 40 |
| mem_uintptr_table_fail | F | 0.000 / 0.005 / 39 | 0.001 / 0.005 / 40 |
| mem_uintptr_table_fallback | S | 0.002 / 0.084 / 41 | 0.002 / 0.086 / 42 |
| shared_pointer_table | S | 0.016 / 0.000 / 39 | 0.015 / 0.000 / 40 |
| shared_pointer_table_false | F | 0.016 / 0.018 / 41 | 0.015 / 0.018 / 41 |
| shared_pointer_table_integer | F | 0.003 / 0.016 / 41 | 0.003 / 0.016 / 42 |
| shared_pointer_table_partial | S | 0.003 / 0.206 / 49 | 0.003 / 0.209 / 50 |
| pointer_difference_roundtrip_false | F | 0.001 / 0.004 / 39 | 0.001 / 0.003 / 40 |
| pointer_difference_callee_false | F | 0.001 / 0.004 / 39 | 0.001 / 0.003 / 40 |

## Validation

The term unit test checks symbolic leaves, a shared DAG, both operand orders,
an omitted leaf with a satisfiable raw solver formula, a complete set with an
unsatisfiable raw formula, exclusions under disjunction, and excluded subtrees.
All four new C fixtures compile and run with Clang ASan+UBSan at all 64 choices;
all sixteen generated probes also pass at every arm (960 native executions).
Distinct native initial values make the false twins reach the error at arm zero;
all safe executions return normally. The full suite passes.

Follow-up issues: #1572 (the fold walks the whole guard on every matching conjunction; bound it or reuse exclusion sets as the guard grows).
