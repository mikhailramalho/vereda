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

## Screening on the original transition

The interval rewrite alone was insufficient. An instrumented walk of
label40 found 15 nodes in the choice DAG for the first step's a9 output.
Only one folded to true. The remaining leaves still involved symbolic
memory. In a separate run of main, the second depth-one solve completed
but the depth-three step timed out. A check number in a property-only
query refers to that subset, so index zero there need not be a9.

The decisive change is to ask a different question of the original
depth-one solver before constructing a fresh walk. Keep the guarded
header operands at the havoc and on the first back edge. In sequential
steps also retain the assumed headers of preceding loops. These records
belong to the step that created the terms. They never enter the reachable
base solver.

Let H be the surviving extra claims after reachable-prefix screening.
For every input visit with guard g and applicable h in H, require
`g => h(input)`. For each proposed output claim q, ask whether this
conjunction holds together with the disjunction of
`back_guard && !q(output)` over its back edges. The original back-edge
guard already includes the original hypotheses and absence of violations
in the assumed iteration. The check reads the output before the next
iteration assumes q. Conjoining all hypotheses at the output as well
would make the preservation test vacuous.

A satisfying assignment refutes preservation even under the strongest
proposed input assumptions. Removing another claim cannot repair that
counterexample. The existing model sweep can therefore reject several
proposals together. A refutation concerns this induction step, never a
reachable failure. If every proposal is refuted, the original step
remains inconclusive and the base can advance. There is no new proof path.
A survivor still needs the expanded walk and all ordinary checks.

The screen requires a settled depth-one step with a retained transition.
It skips refined inner transitions, unavailable input operands, and
division or floating-point abstractions that require exact refinement.
An unavailable output supplies no refutation. Unknown answers keep their
proposals. At greater depth the intermediate hypotheses would also have
to be represented, so the ordinary retry handles those steps.

On label40 the new screen drops both directional differences on the
original transition. The log goes directly from the 21-check step to base
bound 3. There is no 23-check retry at depth one. This removes the repeated
scalar query even when bit-vector simplification alone cannot fold it.

## Sample and results

The 60 ILP32 unreach-call tasks comprise ten Problem05 combinations and
all eleven false FIFO combinations from the #1669 sample, plus 39 minepump
controls. The comparison uses the main binary at `d7e67cdc`, the
same frontend, incremental BMC and k-induction, two verifiers at most, and
60 seconds per task including compilation. S means SUCCESSFUL, F means
FAILED and T means timeout. Expected verdicts come from the task metadata.

The first changed run was interrupted by host memory exhaustion. The
table uses the complete main run and a complete fresh changed run after
recovery, with an 8 GiB address-space limit for the latter. Build activity
and load from other jobs overlapped measurements. The times are local
wall seconds and cannot establish a speedup.

Main produced 31 S, 22 F and 7 T. The change produced 31 S, 25 F and
4 T. All 53 common answers agree with the metadata. Both ring variants
of label42 and label46 with ring 04 went from T to the expected F.
Seven of ten changed ECA logs show both differences refuted before
rebuilding. On both label45 tasks a different step blocked induction.
Label48 timed out before completing even the original step.

| Task | Expected | Main (s) | Change (s) |
|---|---|---:|---:|
| `Problem05_label40+token_ring.01.cil-1` | false | T 60.070 | T 60.031 |
| `Problem05_label41+token_ring.02.cil-1` | false | T 60.021 | T 60.186 |
| `Problem05_label42+token_ring.01.cil-2` | false | T 60.033 | F 59.219 |
| `Problem05_label42+token_ring.04.cil-2` | false | T 60.024 | F 37.714 |
| `Problem05_label44+token_ring.04.cil-1` | false | T 60.024 | T 60.040 |
| `Problem05_label45+token_ring.01.cil-2` | false | F 50.350 | F 57.307 |
| `Problem05_label45+token_ring.04.cil-2` | false | F 19.048 | F 39.208 |
| `Problem05_label46+token_ring.04.cil-2` | false | T 60.042 | F 52.563 |
| `Problem05_label48+token_ring.02.cil-1` | false | T 60.018 | T 60.123 |
| `Problem05_label49+token_ring.09.cil-2` | false | F 59.331 | F 57.199 |
| `pc_sfifo_1.cil-1+token_ring.04.cil-1` | false | F 0.296 | F 0.900 |
| `pc_sfifo_1.cil-1+token_ring.05.cil-1` | false | F 1.126 | F 0.555 |
| `pc_sfifo_1.cil-1+token_ring.13.cil-2` | false | F 0.795 | F 0.847 |
| `pc_sfifo_1.cil-2+token_ring.07.cil-2` | false | F 1.323 | F 0.981 |
| `pc_sfifo_1.cil-2+token_ring.09.cil-2` | false | F 3.043 | F 1.167 |
| `pc_sfifo_1.cil-2+token_ring.12.cil-1` | false | F 3.057 | F 2.101 |
| `pc_sfifo_2.cil-1+token_ring.05.cil-2` | false | F 0.805 | F 1.860 |
| `pc_sfifo_2.cil-1+token_ring.06.cil-1` | false | F 1.983 | F 1.341 |
| `pc_sfifo_2.cil-2+token_ring.09.cil-1` | false | F 0.856 | F 1.374 |
| `pc_sfifo_3.cil+token_ring.07.cil-2` | false | F 6.486 | F 3.417 |
| `pc_sfifo_3.cil+token_ring.10.cil-1` | false | F 5.974 | F 4.590 |
| `minepump_spec1_product01.cil` | true | S 0.343 | S 0.567 |
| `minepump_spec1_product02.cil` | true | S 0.374 | S 0.451 |
| `minepump_spec1_product03.cil` | true | S 0.684 | S 0.384 |
| `minepump_spec1_product04.cil` | true | S 0.718 | S 0.486 |
| `minepump_spec1_product05.cil` | true | S 0.768 | S 0.526 |
| `minepump_spec1_product06.cil` | true | S 1.785 | S 0.548 |
| `minepump_spec1_product07.cil` | true | S 0.354 | S 0.471 |
| `minepump_spec1_product49.cil` | false | F 1.287 | F 0.754 |
| `minepump_spec1_product50.cil` | false | F 4.294 | F 0.778 |
| `minepump_spec1_product51.cil` | false | F 0.434 | F 0.638 |
| `minepump_spec1_product52.cil` | false | F 0.455 | F 0.588 |
| `minepump_spec1_product53.cil` | false | F 0.725 | F 0.366 |
| `minepump_spec1_product54.cil` | false | F 1.348 | F 0.686 |
| `minepump_spec1_product55.cil` | false | F 1.102 | F 0.443 |
| `minepump_spec1_product56.cil` | false | F 0.667 | F 0.728 |
| `minepump_spec1_product57.cil` | true | S 0.935 | S 0.838 |
| `minepump_spec1_product58.cil` | true | S 0.864 | S 0.979 |
| `minepump_spec1_product59.cil` | true | S 1.386 | S 0.885 |
| `minepump_spec1_product60.cil` | true | S 1.161 | S 0.721 |
| `minepump_spec1_product61.cil` | true | S 0.684 | S 0.613 |
| `minepump_spec1_product62.cil` | true | S 0.471 | S 0.463 |
| `minepump_spec1_product63.cil` | true | S 1.058 | S 0.639 |
| `minepump_spec1_product64.cil` | true | S 0.949 | S 0.627 |
| `minepump_spec2_product49.cil` | true | S 0.993 | S 0.748 |
| `minepump_spec2_product50.cil` | true | S 2.218 | S 0.641 |
| `minepump_spec2_product51.cil` | true | S 0.745 | S 0.661 |
| `minepump_spec2_product52.cil` | true | S 1.543 | S 0.711 |
| `minepump_spec2_product53.cil` | true | S 0.444 | S 0.515 |
| `minepump_spec2_product54.cil` | true | S 0.469 | S 0.584 |
| `minepump_spec2_product55.cil` | true | S 1.404 | S 0.909 |
| `minepump_spec2_product56.cil` | true | S 0.551 | S 0.767 |
| `minepump_spec2_product57.cil` | true | S 0.412 | S 0.737 |
| `minepump_spec2_product58.cil` | true | S 0.574 | S 0.647 |
| `minepump_spec2_product59.cil` | true | S 0.762 | S 0.987 |
| `minepump_spec2_product60.cil` | true | S 2.946 | S 0.926 |
| `minepump_spec2_product61.cil` | true | S 0.179 | S 0.583 |
| `minepump_spec2_product62.cil` | true | S 0.179 | S 0.410 |
| `minepump_spec2_product63.cil` | true | S 0.493 | S 0.618 |
| `minepump_spec2_product64.cil` | true | S 0.617 | S 0.809 |

## Regression coverage

The new choice-range twins exercise a loop with stuttering and literal
assignments. The safe case needs the alarm to imply level 2. Changing
the alarm-setting assignment to level 1 allows events 2 then 0 to reach
the error. Both binaries return SUCCESSFUL and FAILED respectively at
both widths. The pump tests additionally require the original transition
to reject the positive coefficient while keeping the negative coefficient
for full validation. In the false pump, dropping other hypotheses makes
the negative coefficient fail later.

The incremental walker unit checks a shared choice DAG with a wrapping
interval, guarded and unconditional inputs, an excluded endpoint and
a symbolic alternative. It checks constant folding and solver equivalence
to the guarded failure formula.

Clang with ASan and UBSan ran all 4096 sequences of six events in
the four event classes. There were zero errors in the safe case and
1185 sequences reaching the error in the false case, with no sanitizer
diagnostics. The 64-bit run was native. Direct 32-bit execution stopped
with SIGSYS here. The 32-bit sanitizer binaries gave the
same counts under QEMU user mode. This is a finite cross-check only.

The two alternating CTest partitions ran with six workers under the
8 GiB address-space cap. The 295-second limit interrupted the first
commands after 1007 and 1058 results. Continuing by pending test name
completed the remaining 1679 and 1628 entries with zero further failures.
Of 5372 distinct entries, 5362 passed and eight were expected skips.
Two existing tests, source_invariants and guarded_witness, failed when
ASan could not reserve its shadow address range under that cap.

## Remaining cost

Serial reruns of all seven main timeouts and four changed timeouts also
reached the limit. All four changed retries refuted both affine claims
on the original step. Label41 was solving the depth-three step at the
limit. Labels 40, 44 and 48 reached base bound 5. Further progress on
these cases requires reducing the cost of later transitions or reachable
queries, independently of the depth-one affine retry.

Follow-up issues: #1679 (nested-loop exit relations across guarded and interprocedural exits, still open), #1723 (unbounded-cell templates, escaped and aggregate cell effects), #1724 (later-bound Boolean ECA solving costs).
