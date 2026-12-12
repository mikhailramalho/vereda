# Cost of finite-choice contradiction folding

Issue #1572 measures `Terms::excludesChoice`, introduced for #1545. The sampled
regression and SV-COMP tasks do not expose substantial repeated guard scanning.
The 64-choice regression does spend 4.7% of its walk in the fold, and a direct
term-level reproduction of the reported growing-guard shape spends 95% there.
Bound the optional proof to 1024 node visits per call. This preserves the
measured membership folds and prevents unbounded rescanning with eleven lines
of production code; no incremental cache or retained guard state is needed.

## Method and task selection

Release build (`-O3 -DNDEBUG`), LLVM 23.1.6, camada 0.27, source revision
26e605c8. Existing regression statistics gave walk-time
rankings: the two store-chain fixtures lead the available Vereda results
(6.517 and 5.665 seconds), followed by conditional stores (1.586 seconds in
one recorded configuration). The imported candidates include the highest
available imported walk, `27_exStbFb` (2.169 seconds), then
`github_1352-success` (1.385 seconds) and `26_exStbKey` (0.658 seconds).
Current measured times differ from those older selection statistics.
The pointer regressions exercise the fold itself; list-ext, Forester, and
lock-free cases exercise allocation and pointer choices inside loops.

Regression measurements use the first RUN line verbatim, substituting its
source directory. The store fixtures have no explicit unwind, conditional
stores use ILP32 and unwind 20001, the nested choice fixture uses LP64 and
unwind 6, and the 64-choice fixture uses unwind 1 and unreach-call. Imported
`27_exStbFb` uses defaults, `26_exStbKey` uses max-k-step 8, and
`github_1352-success` uses its recorded Bitwuzla/malloc/pointer-check flags and
max-k-step 5. SV-COMP list-ext, Forester, and memsafety cases use their `.i`
inputs, ILP32, unwind 12, and valid-memsafety. Uthash uses the SFH test1-1 and
test9-2 `.i` inputs, ILP32, unwind 1100, and unreach-call, both completing.
Each verifier invocation is killed after 60 seconds; solver timeouts below
have completed walks and report the counters before solving. FAILED at a
bounded run can be an unwinding failure; these are not claims about the
unbounded benchmark verdict. UNKNOWN is the unchanged maximum-bound result.

Temporary counters counted every call, each worklist pop (including repeated
DAG nodes), and successful folds. A steady-clock timer surrounded each call
after the disabled-fold switch. Counters were reported after walking and at
driver exit, since release builds intentionally bypass destructors. Timer
cost includes fast eligibility checks and instrumentation, so its share
slightly overestimates the original cost. The off control bypasses the fold
entirely. All counters, timers, switches and driver changes were removed.
Timings vary between runs, even on zero-call fixtures: these are guides, not speedup claims.

## Measured tasks

Two additional valid-memsafety configurations check uthash more fully. SFH
test1-1 at unwind 1100 is FAILED before and after for the forgotten-memory
violation expected by its task metadata. SFH test9-2 at unwind 1100 reaches
the 60-second limit before completing its walk in baseline, bounded and off
variants; no cost total is inferred from those runs. With incremental BMC and
`--unlimited-k-steps`, a 90-second limit gives completed walk counters through
bound 127 in all variants. The table compares exactly that common prefix:
the baseline stops solving bound 127, and the bounded run reaches bound 128.
It is not a completed full-program verdict.

Before and after counts and fold totals are identical on every task below.
The bound is protection against growth; no speedup is claimed for these
real tasks. The off control of the 64-choice regression takes tens of
seconds solving checks that the eight folds remove, despite similar walk
cost. Removing this fold outright would lose that benefit.

| Task | Calls | Guard / ITE pops | Folds | Fold seconds before → after | Walk share before → after | Walk seconds before / off / after | Result before = after |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| vereda/mem_store_chain_reads | 0 | 0 / 0 | 0 | 0.000000 → 0.000000 | 0.00% → 0.00% | 9.055 / 12.744 / 13.082 | SUCCESSFUL |
| vereda/mem_store_two_objects | 0 | 0 / 0 | 0 | 0.000000 → 0.000000 | 0.00% → 0.00% | 7.000 / 9.933 / 10.288 | SUCCESSFUL |
| vereda/mem_lambda_conditional_stores | 0 | 0 / 0 | 0 | 0.000000 → 0.000000 | 0.00% → 0.00% | 2.739 / 3.941 / 3.982 | FAILED |
| vereda/mem_nested_pointer_choice_loop | 0 | 0 / 0 | 0 | 0.000000 → 0.000000 | 0.00% → 0.00% | 0.001 / 0.003 / 0.001 | SUCCESSFUL |
| vereda/mem_pointer_choice_safe | 3800 | 33156 / 49466 | 8 | 0.005457 → 0.005623 | 4.66% → 4.81% | 0.117 / 0.241 / 0.117 | SUCCESSFUL |
| esbmc-unix2/27_exStbFb | 91034 | 24 / 8 | 0 | 0.008989 → 0.008775 | 0.07% → 0.06% | 13.670 / 44.653 / 13.642 | FAILED |
| esbmc-unix2/26_exStbKey | 5886 | 0 / 0 | 0 | 0.000440 → 0.000455 | 0.09% → 0.10% | 0.487 / 0.587 / 0.464 | FAILED |
| esbmc-bitwuzla/github_1352-success | 67344 | 80 / 290 | 0 | 0.004350 → 0.004340 | 0.24% → 0.23% | 1.788 / 3.409 / 1.873 | UNKNOWN |
| list-ext-properties/list-ext | 36702 | 0 / 0 | 0 | 0.002517 → 0.002389 | 0.57% → 0.57% | 0.442 / 0.479 / 0.422 | timeout |
| forester-heap/dll-01-1 | 77852 | 0 / 0 | 0 | 0.005673 → 0.005460 | 1.14% → 1.29% | 0.499 / 0.498 / 0.423 | timeout |
| memsafety/20020406-1 | 194 | 0 / 0 | 0 | 0.000015 → 0.000014 | 0.75% → 0.70% | 0.002 / 0.002 / 0.002 | FAILED |
| memsafety/lockfree-3.0 | 967514 | 12124 / 10600 | 0 | 0.056577 → 0.056609 | 0.62% → 0.71% | 9.093 / 14.898 / 8.024 | timeout |
| uthash-2.0.2/uthash_SFH_test1-1 | 48 | 0 / 0 | 0 | 0.000005 → 0.000005 | 0.16% → 0.15% | 0.003 / 0.003 / 0.003 | SUCCESSFUL |
| uthash-2.0.2/uthash_SFH_test9-2 | 4020 | 0 / 0 | 0 | 0.000415 → 0.000408 | 0.07% → 0.09% | 0.555 / 0.557 / 0.457 | SUCCESSFUL |
| uthash SFH test1-1, valid-memsafety | 6230 | 0 / 0 | 0 | 0.000458 → 0.000381 | 2.18% → 1.03% | 0.021 / 0.055 / 0.037 | FAILED |
| uthash SFH test9-2, valid-memsafety through k127 | 658442 | 0 / 0 | 0 | 0.039920 → 0.039512 | 2.44% → 2.43% | 1.634 / 1.549 / 1.625 | timeout |

## Direct growing-guard reproduction and decision

A temporary term-only probe builds 4096 independent 32-bit choices, each
`ite(condition_i, left_i, right_i) != 0`, and appends each to the same guard
with `land`. Leaves are symbolic, so none of these exclusions covers a choice.
It neither calls the C frontend nor asks the solver to prove the accumulated
formula. Every variant leaves the guard nonconstant, as expected. The probe
was removed from the test source after measurement.

| Variant | Calls | Guard pops | ITE pops | Fold seconds | Construction seconds | Fold share |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Unbounded | 8190 | 16773122 | 8192 | 1.766301 | 1.855914 | 95.17% |
| Fold disabled | 8190 | 0 | 0 | 0 | 0.051217 | 0% |
| Budget 1024 | 8190 | 3931650 | 1024 | 0.385754 | 0.448504 | 86.01% |

The bound cuts construction time 4.14 times (75.8%) and fold time 4.58 times.
It does not eliminate the cost: large paths can still spend up to 1024 visits
on each eligible call. That is a fixed bound rather than a path-length scan.
Budget counts are shared by both equality operands, guard traversal and ITE
coverage, and are charged before deduplication so repeated edges consume work
too. The sets and worklists consequently also have bounded growth per call.
1024 retains the existing 64-choice folds and the new 128-symbol membership
case, while a smaller cutoff risks trading cheap walk work for much larger
solver work. An incremental exclusion cache would add retained state and
lifetime/memory costs to solve a problem not yet substantial in the sampled
real tasks; the fixed bound gives the same guarantee with less code.

On exhaustion the function returns false: this means it failed to establish
a contradiction, not that the formula is satisfiable. `land` constructs its
ordinary And and the solver receives the original terms. A true return still
requires the same complete, exact exclusion proof. Budget exhaustion cannot
produce a wrong SUCCESSFUL or FAILED verdict; it can increase solver work,
and therefore can cause timeouts on choices beyond the budget.

## Validation

The existing term miters still pass. New term coverage checks retain a
128-symbol membership fold; exhaust a guard walk in both operand orders while
the solver independently proves UNSAT; and exhaust ITE walks with both an
incomplete SAT formula and a complete UNSAT formula. There are no new C tests,
so no new native sanitizer fixtures are required. The sampled task outcomes
and fold counts are unchanged, with the stated timeout configurations limiting
verdict comparison. The suite passes.

Follow-up issues: none; the pull request's bench job times the suite.
