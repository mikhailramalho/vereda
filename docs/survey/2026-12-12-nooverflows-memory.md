# NoOverflows-Memory: nested-loop overflow ranges (#1383)

The baseline is main at c2c125351. Of the fourteen tasks left unanswered by the
[earlier array-induction survey](2026-12-10-local-array-induction.md), twelve
now finish and two time out. Fourteen additional candidates were selected from
arithmetic-bearing programs in array-memsafety, array-tiling,
termination-dietlibc and array-lopstr16; one times out. Two further false
memsafety tasks were selected after inspecting their loops; one times out.
This bounded investigation covers thirty candidates, rather than an exhaustive
survey of those folders. All twelve array-tiling candidates finish.

Each YAML supplies the input file, data model and expected no-overflow verdict.
Measurements use no-overflow.prp, --incremental-bmc --k-induction and a
60-second KILL timeout. Times include compilation and are guides from a shared
machine. The baseline gives 23 SUCCESSFUL answers, three FAILED answers and
four timeouts. Every returned answer agrees with its YAML.

| Cause | Tasks | Step and last completed work before the kill |
| --- | ---: | --- |
| Outer bound lost across inner CFG cycle | 1 | rev-2-n-u: step inconclusive through k=1001, step solve 0.002 s; base resumes at k=1501 and spends the remaining budget walking |
| Quotient/product relation not established | 1 | mult_array-alloca-1: step inconclusive through k=4095, exact step solve 0.003 s; base walk at k=4095 takes 11.112 s, then resumes at k=8191 |
| Allocation in loop, postponed | 1 | array-realloc-2: step unavailable, external call malloc; base k=17 walk 14.275 s and solve 7.139 s; killed walking k=19 |
| Deep reachable byte-sum overflow | 1 | stroeder1-alloca-1: step inconclusive through k=4095; killed solving step k=8191 after an 11.080 s step walk; base solve there takes 0.217 s |

In rev-2-n-u, the step is inconclusive and the base case spends its budget
walking nested array loops. Its inner counters are settled, but the outer
increment after an inner loop and the reverse-index subtraction retain overflow
checks. Each precise non-malloc cause in the sample occurs once. The
outer-counter cause admits a small exact change, about fifty lines, that
intersects existing range queries with ranges at dominating contexts and
exposes proved no-wrap arithmetic to the existing CVP/InstCombine passes.

LazyValueInfo loses an outer phi's upper bound while solving the inner CFG
cycle. At the outer body's entry the same SSA operand is still bounded by
`i < 1000`. The settling query now intersects the operand's use-site range
with ranges at dominating block terminators, stopping before its definition.
Queries keep `UndefAllowed=false`. Constants need no extra queries, and a
check already proved by the original query needs no ancestor queries.
Empty ranges continue to settle nothing. No CFG edge changes until all of
these queries finish, so the dominator tree remains valid throughout.

For each context, the operand definition dominates that context and the
context dominates the check. Consequently every path from the latest
execution of the definition to the check passes the context. A range there
constrains that same dynamic SSA value at the check, including when an inner
loop executes repeatedly. A definition after the context is never queried;
in particular a later phi cannot borrow a previous iteration's constraint.
Intersection can overapproximate wrapped ranges, which loses precision but
cannot exclude an actual value. The existing guaranteed-no-wrap-region test
still has to hold for every pair in the resulting operand ranges.

The query also replaces each proved overflow intrinsic with ordinary
arithmetic carrying exactly the corresponding proved nsw or nuw flag, and
an aggregate whose overflow bit is false. Clearing only the overflow extract
was insufficient: the following CVP/InstCombine passes need that arithmetic
to infer that a counter starting at zero and incremented without signed wrap
stays nonnegative. They then settle `1000 - i - 1`. The replacement uses the
same representation as CVP's own overflow-intrinsic rewrite. It is performed
after the range-query traversal, before the existing pass sequence. All
existing eligibility restrictions remain: no multi-property settling,
no llvm.assume, no potentially poisonous division/shift/count function.
No bound, timeout or benchmark name enters the proof.

| No-answer sample | Expected | Before | After | Last reported memory before / after, MB |
| --- | --- | --- | --- | ---: |
| array-multidimensional/rev-2-n-u | true | timeout 60.005 s | SUCCESSFUL 0.145 s | 72 / 33 |
| array-memsafety/mult_array-alloca-1 | true | timeout 60.007 s | timeout 60.008 s | 147 / 147 |
| array-memsafety-realloc/array-realloc-2 | true | timeout 60.006 s | timeout 60.007 s | 1657 / 1658 |
| array-memsafety/stroeder1-alloca-1 | false | timeout 60.006 s | timeout 60.005 s | 1780 / 1777 |

Memory figures are the verifier's last logged peak, lower bounds on a killed
process's eventual peak rather than OS-measured maxima. The GNU time wrapper's
killed-run RSS reports only the timeout process and is not used. All four
baseline no-answer exits are 60-second KILL timeouts; no out-of-memory exit was
observed. The fixed task now has no overflow check left after IR preparation.
One timeout becomes a correct proof and three tasks remain unanswered.

The discovery results include answered controls as well as the no-answer
sample. These baseline measurements are not before/after performance comparisons.

| Candidate, relative to c | Expected no-overflow | Baseline verdict | Seconds |
| --- | --- | --- | ---: |
| array-crafted/bAnd5 | true | SUCCESSFUL | 0.177 |
| array-crafted/bor5 | true | SUCCESSFUL | 0.176 |
| array-crafted/xor5 | true | SUCCESSFUL | 0.18 |
| array-lopstr16/break-2 | true | SUCCESSFUL | 0.147 |
| array-lopstr16/partial_lesser_bound-1 | true | SUCCESSFUL | 0.146 |
| array-memsafety-realloc/array-realloc-2 | true | NO ANSWER | 60.006 |
| array-memsafety/bubblesort-alloca-2 | true | SUCCESSFUL | 1.394 |
| array-memsafety/cstrncmp-alloca-1 | false | FAILED | 0.201 |
| array-memsafety/mult_array-alloca-1 | true | NO ANSWER | 60.007 |
| array-memsafety/stroeder1-alloca-1 | false | NO ANSWER | 60.006 |
| array-multidimensional/rev-2-n-u | true | NO ANSWER | 60.005 |
| array-tiling/mbpr2 | true | SUCCESSFUL | 0.155 |
| array-tiling/mbpr3 | true | SUCCESSFUL | 0.197 |
| array-tiling/nr2 | true | SUCCESSFUL | 0.178 |
| array-tiling/nr3 | true | SUCCESSFUL | 0.196 |
| array-tiling/pnr3 | true | SUCCESSFUL | 0.177 |
| array-tiling/pnr5 | true | SUCCESSFUL | 0.177 |
| array-tiling/poly1 | true | SUCCESSFUL | 0.167 |
| array-tiling/pr2 | true | SUCCESSFUL | 0.149 |
| array-tiling/pr3 | true | SUCCESSFUL | 0.17 |
| array-tiling/revcpyswp2 | true | SUCCESSFUL | 0.225 |
| array-tiling/rewrev | true | SUCCESSFUL | 0.162 |
| array-tiling/tcpy | true | SUCCESSFUL | 0.173 |
| list-ext-properties/test-0504_1 | true | SUCCESSFUL | 0.149 |
| reducercommutativity/max | true | SUCCESSFUL | 0.172 |
| termination-dietlibc/basename-3 | true | SUCCESSFUL | 0.152 |
| termination-dietlibc/strdup | true | SUCCESSFUL | 0.151 |
| termination-dietlibc/strtol | false | FAILED | 0.185 |
| termination-dietlibc/strtoul | false | FAILED | 0.158 |
| termination-memory-alloca/HarrisLalNoriRajamani-2010SAS-Fig3-alloca | true | SUCCESSFUL | 0.237 |

The safe C regression uses two nested walks over a small array. Its FAILED
twin keeps a real overflow in the first nested walk. Native clang 23 builds
use ASan+UBSan, NATIVE_TEST, no sanitizer recovery and a finite definition of
the nondeterministic builtin. The native results agree with the expectations.

| Regression | Models | Before | After | Native ASan+UBSan |
| --- | --- | --- | --- | --- |
| overflow_nested_entry_range_safe | ILP32 and LP64 | UNKNOWN at max-k-step 7 | SUCCESSFUL, no overflow check left | exit 0 |
| overflow_nested_entry_range_false | ILP32 and LP64 | FAILED | FAILED | signed INT_MAX+1 overflow, exit 1 |

The CMake configuration and full Ninja build succeed. Both full-label test
halves finish inside their 295-second KILL limits. There are ten existing skips,
five in each half; none is a new test. No test fails, and the diff whitespace
check passes.

| Validation | Invocations | Failures | Skips | Wall time, s |
| --- | ---: | ---: | ---: | ---: |
| Focused new tests | 4 | 0 | 0 | 2.50 |
| Vereda label, odd half | 2446 | 0 | 5 | 109.72 |
| Vereda label, even half | 2445 | 0 | 5 | 142.29 |

The remaining array-realloc-2 task stops at malloc in the inductive step.
That work is postponed under #1440.

The remaining mult_array-alloca-1 task needs a relation between a positive
length, a factor bounded by a quotient, and their product. Its function is
excluded from late settling by dynamic division and remainder. Merely enabling
CVP there would bypass the poison guard. A separate proof must first establish
division and remainder definedness without assuming their own definedness,
then preserve the checked quotient/product relation at the loop header,
validate initiation and consecution, and prove the product and increment checks
with exact bit-vector equations. Independent operand intervals cannot express
that relation.

The remaining stroeder1-alloca-1 task has a deep real counterexample: each
iteration adds a signed char to an int accumulator. Choosing 127 each time
takes 16,909,321 additions to overflow INT_MAX. Its step is correctly
inconclusive; an induction countermodel must never be reported as a reachable
failure. Exact acceleration would need to preserve the byte-load semantics
and the realizability of a repeated additive effect, then construct and
validate a reachable overflow trace. This needs a separate memory and trace
mechanism.

Follow-up issues: #1440 (array-realloc-2), #1581 (mult_array-alloca-1). stroeder1-alloca-1 needs an accelerated counterexample of about 17 million iterations and is not filed.
