# isl versus Crab for loop-header candidates (#35)

Measured on 2026-12-07 in this PR #1093 worktree, on CPUs 65–69.
Recommendation: try isl affine equalities first for this scalar candidate hook.
It recovers the required facts on all three tasks without another dependency.
Use Crab zones if relational inequalities become the target; isl is not a
ready-made polyhedral abstract interpreter and supplies no widening operator.
The installed library reports `isl-0.27-89-gdc16f8e3-IMath-32`.
Header searches and archive symbols contain no set/basic-set widening API.
`isl_set_union` preserves disjunctions; convex hull joins them into a polyhedron.
Neither union nor convex hull forces convergence of an increasing counter.
`isl_set_polyhedral_hull` removes existential divisions; convex hull has a
restriction on existential variables documented in the [isl manual](https://libisl.sourceforge.io/user.html).
`isl_set_affine_hull` keeps equalities, including relations such as `w-x=0`.
Projection existentially removes dimensions; maps implement parallel assignment.
Parameters represent unchanged symbolic values: the scratch API probe keeps
`y=x` with parameter `N`, then projects `y` away. This uses exact integers,
not LLVM bitvectors; unsigned comparisons and overflow need separate handling.
Polly builds iteration domains from SCEV and branch constraints in
[ScopBuilder](https://github.com/llvm/llvm-project/blob/main/polly/lib/Analysis/ScopBuilder.cpp),
not a general invariant fixpoint with widening. Its installed header occurrence
of “widens” concerns array delinearization, not abstract-domain convergence.
`scratch/isl_candidates.cpp` reads LLVM IR and analyzes `main` with a worklist.
It tracks integer SSA values, affine add/sub/constant multiplication, branch
comparisons and simultaneous edge phis; other results become unconstrained.
It unions paths and takes affine hulls at loop headers, then projects output
onto header phis. Increasing affine spaces terminate without iteration budgets
for this equality fragment. It retains inequalities between headers to prune
infeasible paths. Global initializers are read only when main has no stores;
this ignores call effects and is a prototype restriction, not a sound analysis.
No candidate is installed as an assumption: production must export constraints
to Candidate and retain the existing base/step validation over bitvectors.
The three ILP32 inputs use vereda.py CLANG_FLAGS and opt mem2reg; actual
`--keep-ir --dump-ir-only` output was also checked and gives the same equalities.
Seven sequential runs after the build, before CTest, gave these medians:

| Task | isl header facts | Analysis / process wall ms | Crab zones/octagons |
|---|---|---|---|
| eq1 | w=x, y=z | 252.6 / 264.9 | same equalities |
| const | s=0 | 32.7 / 43.4 | s=0 |
| conflict_branch4 | a=0, st=0 | 114.5 / 128.6 | also SIZE=200000, 0<=c<=200000 |

Crab reran the survey binary against hand-written CFGs: 0.05 s wall for its
whole suite of domains and tasks. This is not a matched front-end benchmark.
isl is slower here; parsing string maps and tracking every SSA temporary cost
work. The survey’s Crab precision results were reproduced in scratch/crab.log.
Linking the archive into a copy of Vereda succeeded with forced extraction of
isl_ctx_alloc and isl_set_affine_hull. nm confirms definitions and bundled
sioimath symbols, with no GMP references; the standalone probe needs no -lgmp.
isl and imath are MIT ([Polly](https://polly.llvm.org/)); Crab is Apache-2.0,
with Boost and GMP dependencies. PollyISL availability must be checked in CMake.
Estimate, not measured: production isl equality support needs 400–700 lines and
3–5 days; Crab zones/octagons needs 600–1000 lines and 1–2 weeks including setup.
Both need the scalar translator, constraint export and integration tests.
Validation: fresh build passed. Vereda: 3291 passed, 3 skipped after 12 reruns.
The timeout wrapper needed foreground mode and Rust compiler metadata; all 12 reruns passed.
The k-induction selection: 71 passed, 28 skipped, 0 failed (99 tests).
Six scratch checks passed, including three violating IR mutations losing facts.
Three native ASan/UBSan runs passed; one input sequence, leak detection disabled.
Since this was measured, the producers in #1093 and #1096 find all three
facts themselves (s=0 and a=0, st=0 by intervals, w=x and y=z by preserved
differences), so an isl equality producer would duplicate them today. What
neither gives is relational inequalities, which is where Crab's zones and
octagons would add something; isl stays the cheaper option if equalities
over more than two values turn out to matter.

Follow-up issues: none filed; the decision between them waits for tasks
that need relational inequalities.
