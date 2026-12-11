# Entry-reachable repeated-state audits (#1498)

## Diagnosis

The starting tree is 80e3a514 (the unmerged #1422 checked-arithmetic change,
including #1462). Its binary was built first. All six cleanup-only LDV tasks of #1498 time out at 60 seconds with
termination.prp, --incremental-bmc and --k-induction. Their YAML data model
is LP64.

Normal and checked loads were dumped with --dump-ir-only for each input.
For diagnosis only, a temporary driver made that option select loadModule(true);
the driver was restored before the fixed build.
Normalization removes debug metadata, attribute numbers and predecessor comments.
Among main, ldv_initialize, ldv_check_final_state, ldv_blast_assert, reach_error
and assume_abort_if_not, the only instruction differences are these disconnected
blocks of main:

| tasks (each driver family) | removed blocks | rejecting instructions |
|---|---|---|
| 32_1 kfifo_buf, ring_sw, zram | %0, if.then2, if.else3 | bare unreachable in if.then2 and if.else3 |
| 43_1a kfifo_buf, ring_sw, zram | %0, if.then, if.else, switch_break, if.end | bare unreachable in if.then and if.end |

The CIL source jumps directly into labels inside an if (0). Clang leaves a
predecessorless block %0 that branches on false into disconnected arms.
InstCombine replaces their dead terminators with bare unreachable. The normal
pipeline has no general CFG cleanup: pruneUnreachable tracks globals and
functions, not basic blocks; bdce, scalarizer, loop-simplify and lcssa do not
remove these blocks. The checked load explicitly folds terminators and calls
removeUnreachableBlocks on admitted functions, so its audit sees no such blocks.

The execution walk does not visit these disconnected blocks. The blocking
visit is recurrentFunction's whole-function instruction audit. It reaches
if.then2 (32_1) or if.then (43_1a), rejects the bare unreachable, caches false,
and prevents recurrentVisit from recording a repeated-header claim. The solver
therefore keeps finding reachable unwinding assertions without a lasso claim.

## Exact change and argument

Restrict that prepared-IR audit to the entry-reachable CFG, using the same
ReversePostOrderTraversal used by FunctionInfo. Every conditional successor
remains included, even for a constant condition. No assumptions, null stores,
poison, solver feasibility or elapsed time establish unreachability. A block
without a CFG path from the function entry cannot occur in any execution from
that entry, including a prefix or a header-to-header path. Omitting only those
blocks cannot admit an undefined or inexact operation on an execution used by
the repeated-state proof. Reachable phi operands and all existing admission,
call, recursion, state and solver checks remain audited as before.

This applies equally to recursively audited callees. It neither mutates the
prepared module nor changes ordinary execution, finite-loop proofs or library
models. The final --dump-ir-only output matches the starting output for all six
inputs after removing only the temporary ModuleID/source_filename. No second
load is introduced. The existing checked-arithmetic fallback remains unchanged.

## Validation

The new termination_lasso_dead_blocks_false C regression reproduces the CIL
jump/if (0) shape without undefined functions or operations. In both ILP32 and
LP64 the starting binary gives UNKNOWN through bound 4; the fixed binary gives
FALSE_TERMINATION at bound 1 via repeated loop-header state. It passes ctest.
Native clang ASan/UBSan builds use a harness defining the verifier nondeterministic
builtin: zero exits 0, one loops until killed after two seconds, both without
diagnostics. Leak detection is disabled because LeakSanitizer cannot inspect
processes in this environment; address and undefined-behaviour checks stay on.

The six paired 30-second runs change six timeouts into six correct FALSE answers.
The requested ctest halves both pass:

- 100% tests passed, 0 tests failed out of 2106 (73.72 s; three skips).
- 100% tests passed, 0 tests failed out of 2105 (106.68 s; two skips).

The full paired termination sweep uses the supplied 2,657-entry list and
termination.prp, --incremental-bmc, --k-induction, each YAML data model and a
30-second limit including compilation. At most 20 invocations run at once;
each worker is pinned to one CPU in 40–59. Each task's binary order rotates,
and both versions use the same CPU. No build or ctest overlaps this sweep.

| verdict | starting binary | fixed binary |
|---|---:|---:|
| TRUE | 1,291 | 1,291 |
| FALSE | 295 | 325 |
| UNKNOWN | 52 | 52 |
| timeout | 997 | 967 |
| unsupported witness validation | 22 | 22 |

All 2,657 records are present once per binary, with identical task sets and
paired CPU assignments. There are zero wrong answers and zero lost starting
answers, task by task. Thirty timeouts become correct FALSE answers: the six
requested cases and 24 more ldv-linux-3.4-simple inputs with the same goto into
if (0) shape. Every gain reports repeated loop-header state without preparing
the checked-arithmetic fallback. The error logs are exactly the 22 unsupported
witness-validation invocations (extra positional arguments), matching between
versions. Binary hashes still match the manifest after completion.

The requested six in the full 20-worker sweep are:

| task family | driver | starting | fixed (full sweep) |
|---|---|---|---|
| 32_1 | kfifo_buf | timeout (30 s) | FALSE, 0.310 s |
| 32_1 | ring_sw | timeout (30 s) | FALSE, 0.420 s |
| 32_1 | zram | timeout (30 s) | FALSE, 0.514 s |
| 43_1a | kfifo_buf | timeout (30 s) | FALSE, 0.245 s |
| 43_1a | ring_sw | timeout (30 s) | FALSE, 0.340 s |
| 43_1a | zram | timeout (30 s) | FALSE, 0.508 s |

These are fresh full-sweep totals. The prior #1422 survey had one more TRUE:
argv-c/natsteven_sorts_mer (then 25.611 s), which times out with both binaries
here. An isolated same-CPU paired replay also times out with both binaries
(30.019 s starting, 30.016 s fixed);. The full table above keeps the
original measurements. The previous TRUE could not be reproduced in 30 s
with either binary.

Ordinary preparation is untouched, so the conditional request for the 1,198
Loops and Arrays reachability sweep does not apply.

Follow-up issues: none.
