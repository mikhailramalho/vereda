# Fold comparisons over constant choice chains

The ReachSafety sweep found many solver-decided branches whose conditions
remained in the term graph: a state variable selected from constants was
compared with a constant. A one-level choice was already lifted, but a nested
choice stopped the rewrite. Fold bounded bit-vector choice trees with constant
leaves to Boolean choices. Boolean Ite and comparison folding then reduce
constant arms, allowing path facts to decide the remaining guards.

The originating sweep counted `eq(C, ite(eq(V,C), C, ite(_,C,_)))` 112,922
times in 1,076 tasks, `eq(C, ite(And(_,_), C, ite(_,C,_)))` 47,589 times in
701 tasks, `eq(ite(_,_,C), C)` 22,797 times in 1,982 tasks, and
`eq(ite(_,V,_), V)` 11,477 times in 1,744 tasks.

The rewrite accepts at most 32 nested Ite nodes and 128 distinct term/depth
states. It memoizes each folded choice by term, so shared DAGs are processed in
time proportional to their validated size. Deeper or larger trees and trees
with nonconstant leaves retain their original comparison. For a mixed choice
with a compared constant in one arm, use `g || a == c` or `!g || a == c` only
when the other arm has at most 32 nodes. These rules are restricted to
bit-vectors, so floating-point comparisons keep their existing semantics.
Boolean decisions now also walk And, Or and Boolean Ite terms, bounded to 64
levels, so the introduced guard formulas can be decided under path facts.

The C regression assigns a state from several constants and sends it to a
noinline check. On main, the walk retains one assertion check; this branch
folds the impossible state comparison before the check and reports zero checks.
The C++ test checks both argument orders, nested and over-limit chains, mixed
arms, shared subtrees, and solver equivalence of the rewritten conditions.

## Measurements and validation

All test commands use cores 40-79, LLVM 23.1.6, rustc 1.100.0, and the existing
camada 0.26 dependency build. The full Vereda CTest suite has 0 failures among
1,039 tests: 1,038 pass and the existing `lib_sprintf_overflow` test is
skipped. The imported sample (`ctest -LE vereda -I 1,8000,7 -j36`) has 0
failures among 934 selected tests; tests skipped by their modes remain skipped.

For formula size, compare main b10cbdbe and this branch with
`--dump-smt-only --max-k-step 8` on eight tasks drawn from eca-rers2012,
hardness, combinations, and hardware-verification-bv. Five produced formulas:
four changed, one was identical, and three timed out at the 35-second per-dump
limit. The changed formulas were 2.6% and 2.1% smaller, and 0.2% and 1.9%
larger. Across those four formulas the combined output size fell 0.7%; assertion
counts were unchanged. This small sample does not establish an overall solver
speedup.

The decided-guard comparison uses 41 ECA/hardness tasks selected from baseline
logs for the two nested constant-choice patterns observed there. The
`eq(C,ite(eq(V,C),C,ite(_,C,_)))` branch-side-dead pattern fell from 16,520
occurrences in 40 tasks to zero. The
`eq(C,ite(And(_,_),C,ite(_,C,_)))` pattern fell from 2,982 occurrences in 41
tasks to three in one task. The other two patterns from #597 were absent in
these ECA/hardness logs. The comparison is bounded to the selected tasks, not a
full ReachSafety rerun.

The lperf comparison uses `tasks108.txt` plus 12 ECA and 12 hardness tasks,
three paired runs per task, and a 60-second CPU limit. The sum of per-task
median CPU times is 4,789.64 s on main and 4,787.17 s here (-0.05%). Both
revisions were correct on every run for 71 of 132 tasks. Most of the total is
at the timeout limit, so the aggregate is not a sensitive measure of smaller
changes. Tasks whose median moved more than 5%:

| Task | Main CPU s | Branch CPU s | Change |
|---|---:|---:|---:|
| `array-programs/copysome1-2.yml` | 29.51 | 31.03 | +5.2% |
| `loops/sum01-2.yml` | 39.99 | 43.47 | +8.7% |
| `ntdrivers/parport.i.cil-1.yml` | 21.07 | 8.35 | -60.4% |
| `list-ext2-properties/list_and_tree_cnstr-1.yml` | 18.15 | 19.25 | +6.1% |
| `nla-digbench-scaling/hard-u_valuebound50.yml` | 5.41 | 5.85 | +8.1% |
| `list-ext2-properties/simple_search_value-2.yml` | 9.24 | 3.54 | -61.7% |
| `list-ext2-properties/simple_and_skiplist_2lvl-1.yml` | 3.36 | 4.42 | +31.5% |
| `array-multidimensional/copy-2-u.yml` | 3.42 | 3.72 | +8.8% |
| `neural-networks/batchnorm_8_safe.c-amalgamation.yml` | 7.24 | 6.67 | -7.9% |
| `neural-networks/tanh_w64_r2_case_1_unsafe.c-amalgamation.yml` | 57.80 | 54.22 | -6.2% |
| `float-benchs/interpolation2.c.v+nlh-reducer.yml` | 2.94 | 3.35 | +13.9% |
| `floats-cdfpl/newton_1_8.yml` | 10.99 | 11.65 | +6.0% |
| `neural-networks/prop_bool_v8_c16_unsafe.c-amalgamation.yml` | 6.03 | 5.63 | -6.6% |
| `neural-networks/tanh_w32_r1_case_0_unsafe.c-amalgamation.yml` | 48.33 | 60.38 | +24.9% |
| `eca-rers2012/Problem02_label43.yml` | 0.53 | 0.44 | -17.0% |
| `hardness/hardness_kloop_25_1loop_file-195.yml` | 0.35 | 0.33 | -5.7% |

The `simple_and_skiplist` change reproduced in an isolated five-run comparison:
1.77 s median on main and 2.36 s here, with the same verdict every run. This
is a 0.59 s increase on a 1.77 s task. A five-run isolated repeat of
`softsign_w16_r4_case_0_safe` produced the same
`TIMEOUT/TRUE` status set on both revisions. Other neural-network status
differences in the broad run were OOM/timeout outcomes near the 6 GiB limit.

The decided-guard sweep build merged the first implementation commit
`94bd38b1`; the later shared-subtree memoization commit changes rewrite cost,
not the resulting formulas. PR #594 also changes `Terms::decided` in this file.
Its per-query Ite budget initialization and this change's Boolean
recursion/depth bound touch the same function and should be combined when the
branches meet. The equality rewrite itself is separate from #594's range and
shape walks.

## Review: equality learning and Boolean decision cost

Construction-time rewriting removes the Eq node from which Encoder::learn
would otherwise record the selected state value. This can prevent later
arithmetic, indices, or stores from using that direct equality fact. Compare
the ten tasks in eca10.txt at a 300-second limit, three paired runs each,
main b10cbdbe against implementation 3dc2147d, before choosing whether to move
the rewrite into path-local decisions. Both builds solve the same three tasks;
the other seven time out in both. Problem16_label43 improves from 227.80 to
180.69 CPU seconds (-20.7%), Problem18_label45 from 127.79 to 120.92 (-5.4%),
and Problem18_label03 from 137.62 to 137.05 (-0.4%, within the run spread).
No task regresses in this sample, so retain construction-time rewriting.
The sample does not establish that losing the direct equality fact is harmless
for every later use of a state value.

Boolean decisions now short-circuit And on false and Or on true, and share a
64-call budget across each top-level decision. This bounds repeated visits to
shared subterms independently of depth. When combining #604, initialize its
range budgets only for the top-level decision, rather than resetting them on
each recursive Boolean decision. Correct the C regression comment to match its
states 0 through 3 and impossible state 4, and clarify that validation counts
(term, depth) pairs.
