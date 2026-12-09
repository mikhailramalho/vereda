The scan covered ~/tools/sv-benchmarks/c with clang 23.1.6 and the front
end's CLANG_FLAGS, each task's C standard, and its ILP32 or LP64 target.
It counted calls whose operand is a Function but getCalledFunction is null.
There were 24,260 YAML files with unreach-call. Excluding 118 witness
validation tasks left 24,142 source tasks. Two did not compile: one named
a missing input, and atomic-qual-cast was rejected by clang.

Of 24,140 compiled tasks, 2,757 had mismatched direct calls. There were
2,682 tasks with __VERIFIER_* callees and 75 with the external LDV model
declarations ldv_assume or ldv_xmalloc. No affected callee had a definition.
The call-site counts were 57,003 verifier builtins and 159 LDV declarations.
Of the affected tasks, 2,674 were ILP32 and 83 were LP64.
The LDV declarations are not implemented by Vereda's library models.

src/ir/callee.h now shares callee resolution through stripPointerCasts.
The analyses and walker use it for effects and call traversal. Recurrences
has no direct lookup; candidates supplies its reachable functions.
Interval seeding treats missing or differently typed actuals as unknown.
Extra actuals are ignored. Return ranges require matching return types.
Concrete evaluation declines unknown actuals. Write and provenance mapping
check actual types. Signature checks on proof certificates remain.

The walker already handled mismatched declarations by name. It now also
binds each missing formal of a definition to a fresh value per activation.
Pointer formals use the same unknown-address representation as nondet
pointers. Extra actuals do not bind formals. IR preparation hides incomplete
direct-call targets during InstCombine, which otherwise supplies zero for
the absent arguments. It restores the targets before analysis and walking.
Compatible argument and result conversions still use the existing IR pass.
Remaining raw getCalledFunction uses concern intrinsic encoding or
signature-sensitive IR transformations.

Measured the same 60 affected tasks from 60 directories before and after,
including systemc/pc_sfifo_3.cil.yml. Each used --property-file --k-induction
and gnutimeout -s KILL 300. Commands used CPUs 20-39 and four verifiers at most.
Both runs gave 16 SUCCESSFUL, 12 FAILED, 9 UNKNOWN and 23 timeouts.
No verdict changed or disagreed with the YAML expectation.
Summed wall times were 6,953.746 seconds before and 6,953.568 after.
Median wall times were 1.612 seconds before and 1.647 after.
Per-task verdicts and times are in scratch/comparison.csv.
pc_sfifo_3 timed out at 300.004 seconds in both runs. Its after log contains
@c_dr_pc in [0,2), but induction still rejects an inner loop without a
constant bound. No change to inner-loop eligibility was made.

The final build passed. The vereda suite had 3,472 passes, 5 skips and no
failures. The separate kinduction subset had 195 passes, 27 skips and no
failures. CTest used -j16 with four scheduling slots per test, including
imported suites, to limit verifier concurrency to four.
All 10 new regression runs passed, including missing scalar and
pointer formals, fresh values across activations, and ignored extra actuals.
The missing-argument regression now fails as expected in BMC and induction;
main previously reported SUCCESSFUL. The safe C case changed from UNKNOWN
at bound 3 to SUCCESSFUL. Both C examples passed native ASan and UBSan runs.
Leak detection was disabled because the sandbox blocks LeakSanitizer.
Calls undefined in C remain IR-only tests. All changes remain uncommitted.

Follow-up issues: pc_sfifo_3's inner loop without a constant bound is #1157, whose
stack (#1168, #1172, #1180, #1188) reaches pc_sfifo_3; with this change its interval
analysis keeps the global it needs. The 75 LDV calls go to bodyless model
declarations, which the walker already treats by name. The two uncompiled
tasks are known clang errors, not Vereda's.
