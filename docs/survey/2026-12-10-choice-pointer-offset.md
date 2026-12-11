# Cancel a common pointer base through a choice

Issue #1428, 2026-12-10. Baseline is origin/main at
`4efb5fc4bc727758a0f6e8c73dcf082d9fa4fcba`, which includes #1427's final rule.

The earlier reductions did not preserve the slow solve. The new
`choice_pointer_offset.c` does: its helper joins `&pa` and `&pb` at
`phi ptr [@pa], [@pb]`, loads a pointer through that join, and reads its
pointee. Redundant branch assumptions preserve the phi during IR preparation;
they impose no additional restriction. Both pointers address one struct, at
ILP32 byte offsets 8 and 12. The first read controls a store to another field;
the property repeats the read and product after that store. Unsigned arithmetic
makes all products defined, including wraparound.

On unmodified main, `--dump-smt-only --max-k-step 1` emits
`bvsub(ite(c, bvadd(base, 8), bvadd(base, 12)), base)`. The offset feeds four
byte selects from different store chains for the two products. The 6,625-byte
QF_ABV formula does not solve within 60 seconds. With the fold the dump is a
330-byte QF_BV formula whose violation assertion is literally false. Direct
verification takes 0.011 seconds internally, proving the finite base case.
The false variant swaps the expected result and reports FAILED both before
(0.033 seconds internally) and after (0.012 seconds internally).

`Terms::cancel(sum, part)` returns a residual equal to `sum - part`, or no
result. If both choice arms yield residuals, choosing those residuals with the
original condition preserves this equality for every condition and every base:
`ite(c, x, y) - p = ite(c, x - p, y - p)`. This is an identity modulo the
bitvector width, with no overflow precondition. The rule does not choose a
constant independent of c: it preserves c and both residuals. If either arm
cannot cancel, or the existing shared traversal budget runs out, it returns
no result and the caller keeps the original subtraction. No new traversal
budget, solver mode, or heuristic is introduced.

The existing `linear_sums` term-builder unit test now checks the structural
fold at widths 1, 8, 32 and 64 (the one-bit case is degenerate), an arm equal
to the base, nested choices, and failure on either arm. Solver equivalence
checks quantify over symbolic conditions and bases, including modular
wraparound. Its structural assertion fails on the baseline and passes after.
The safe and false C regressions use only verifier builtins and reach_error
with unreach-call.prp. Native clang builds with ASan and UBSan pass 10,000
seeded safe executions; the false variant exits through reach_error with
status 77. Native harness definitions supply the nondeterministic builtin,
assumption and error hook. Leak detection was disabled because LeakSanitizer
cannot run under the sandbox's ptrace restrictions; address and undefined
behavior instrumentation remained enabled. Native sampling is not exhaustive.

The exact 30 wrapper tasks come from the earlier diagnosis's
`/var/tmp/vereda-agents/1382/tasks.txt`. Each YAML specifies ILP32 and true.
Runs use the preprocessed .i inputs, `-m32 --incremental-bmc --k-induction
--property-file tests/vereda/properties/unreach-call.prp`, a 60-second KILL
limit per task, and a 6-GiB virtual-memory limit. Ten tasks run concurrently,
all pinned to CPUs 40-59, with affinity inherited by children. The baseline
binary was copied before editing the implementation. Times below are external
wall times including the frontend. This shared machine and overlapping build
or suite activity make the times rough guides only; the benchmark-machine
run remains with the reviewer. No task reports FAILED or UNKNOWN: each is
SUCCESSFUL or killed at 60 seconds.

| Task | Before (s) | After (s) |
|---|---:|---:|
| wrapper_sp_file-69 | timeout 60 | SUCCESSFUL 0.214 |
| wrapper_sp_file-163 | timeout 60 | SUCCESSFUL 0.258 |
| wrapper_sp_file-150 | timeout 60 | SUCCESSFUL 0.153 |
| wrapper_sp_file-21 | timeout 60 | SUCCESSFUL 0.413 |
| wrapper_sp_file-146 | timeout 60 | SUCCESSFUL 0.251 |
| wrapper_sp_file-131 | timeout 60 | SUCCESSFUL 1.089 |
| wrapper_ap_file-69 | timeout 60 | SUCCESSFUL 0.209 |
| wrapper_sp_file-198 | timeout 60 | SUCCESSFUL 0.945 |
| wrapper_sp_file-110 | timeout 60 | SUCCESSFUL 0.258 |
| wrapper_sp_file-184 | timeout 60 | SUCCESSFUL 0.627 |
| wrapper_s_file-44 | timeout 60 | timeout 60 |
| wrapper_sp_file-120 | timeout 60 | SUCCESSFUL 2.278 |
| wrapper_sp_file-199 | timeout 60 | SUCCESSFUL 0.989 |
| wrapper_sp_file-148 | timeout 60 | SUCCESSFUL 0.566 |
| wrapper_sp_file-176 | SUCCESSFUL 1.417 | SUCCESSFUL 1.006 |
| wrapper_sp_file-164 | SUCCESSFUL 32.514 | SUCCESSFUL 1.765 |
| wrapper_sp_file-135 | timeout 60 | timeout 60 |
| wrapper_sp_file-44 | timeout 60 | timeout 60 |
| wrapper_sp_file-179 | timeout 60 | SUCCESSFUL 2.226 |
| wrapper_sp_file-4 | timeout 60 | SUCCESSFUL 0.287 |
| wrapper_ap_file-148 | timeout 60 | SUCCESSFUL 0.570 |
| wrapper_sp_file-72 | timeout 60 | SUCCESSFUL 2.708 |
| wrapper_ap_file-163 | timeout 60 | SUCCESSFUL 0.277 |
| wrapper_sp_file-31 | SUCCESSFUL 1.766 | SUCCESSFUL 1.857 |
| wrapper_sp_file-50 | timeout 60 | SUCCESSFUL 0.678 |
| wrapper_ap_file-131 | timeout 60 | SUCCESSFUL 1.185 |
| wrapper_ap_file-4 | timeout 60 | SUCCESSFUL 0.275 |
| wrapper_ap_file-63 | timeout 60 | SUCCESSFUL 0.203 |
| wrapper_ap_file-123 | timeout 60 | SUCCESSFUL 1.016 |
| wrapper_ap_file-110 | timeout 60 | SUCCESSFUL 0.265 |

The fold raises the number proved from 3 to 27. The three remaining timeouts
are part of the previously diagnosed residual wrapper group. Further work on
their formulas is outside this common-base cancellation change.

Build uses LLVM 23, cached camada and mimalloc from
`/var/tmp/vereda-deps-llvm23`, and the requested stable rustc. The first
configure omitted VEREDA_DEPS_DIR and could not download dependencies offline;
reconfiguration with the cache and removal of its stale MIMALLOC_SOURCE_DIR
cache entry succeeded. `build` links to `build-codex` for frontend tests.
All owned local command launches were pinned to CPUs 40-59, as specifically
requested for this task. No network access, git history changes or commits
were used.

The requested suite batches completed successfully under the 295-second
outer KILL limit, in the requested order:

```text
ctest -L vereda -j16 -I 1,,2
100% tests passed, 0 tests failed out of 2082
vereda    = 879.88 sec*proc (2082 tests)
Total Test time (real) =  67.13 sec

ctest -L vereda -j16 -I 2,,2
100% tests passed, 0 tests failed out of 2081
vereda    = 1453.09 sec*proc (2081 tests)
Total Test time (real) =  93.53 sec
```

First-batch skips: `interval_calls_contexts_safe@run2`,
`path_facts_late_branch`, `termination_pointer_phi_list_safe@run2`.
Second-batch skips: `interval_calls_contexts_safe`,
`termination_pointer_phi_list_safe`. No test failures or outer timeouts.
The three focused tests also pass (0 failed out of 3). `git diff --check`
passes. The full suite was run after the fold; the new assertions, reduced C
cases and wrapper sweep have baseline comparisons.


Follow-up issues: #1430 (the wrapper tasks that still time out, here s file 44 and sp files 44 and 135); benchmark-machine timings are taken on the pull request.
