# Checking k-induction guards in CI (#1130)

## What the check measures

Run `cmake --build build --target check-guard-mutation` after configuring.
The Tests workflow runs this target on main and on pull requests touching
the walker, analysis, driver, k-induction tests or audit machinery. The
controller builds the verifier and both model libraries in a disposable
copy. It validates **all** anchors and test paths before selecting the
rows with a `baseline` for CI.

A negative program must meet its header expectations and give the pinned
FAILED or UNKNOWN on the pristine build. Every RUN must then fail its
expectations with SUCCESSFUL on the mutant. The runner checks the verdict
against the process exit code. This excludes crashes, timeouts, build
errors and diagnostic changes from the evidence for a false proof.
The controller restores the copied source after each experiment. Per-run
logs and results are in `build/scratch/guard-mutation`.

The one conditional experiment is `claim-recursion`. The call audit
normally blocks the step before a recursion claim can be made. The
controller first applies only `call-refusal-03` and verifies that the
program still meets its expectations with the same UNKNOWN verdict.
It then removes the recursion obligation in that build. The step can
now assume away the cut and prove a program that fails at outer iteration
10 and recursion depth 70. This measures the second guard independently
of the effect of admitting recursion.

## Inventory after merging main

The manifest starts with the 68 entries at `7c7b48f03`. It adds
`callee-capture`, `candidate-inner-entry`, `candidate-base` and
`shifted-incoming`, plus 15 mutations for the newer header write and
repeated-state analyses. The store destination now uses the local
`dest`. The global-root replacement needs braces so the following
`else` still belongs to the outer test. Without braces it marked a
skipped global as an unknown write and the mutant still found the error.

The table gives the 20 CI mutations and their programs under
`tests/vereda/kinduction_*`. Both data models run for every row.
Only the three marked UNKNOWN start with that verdict. The rest start
with FAILED.

| Mutations | Negative program |
| --- | --- |
| candidate-entry, candidate-inner-entry | inner_comparison_false |
| candidate-after-havoc, candidate-ordinary-obligation, cross-step-drop | sequential_drop_false |
| claim-unwinding | guard_unwinding_false (UNKNOWN) |
| claim-recursion with the refusal-only control | guard_recursion_false (UNKNOWN) |
| callee-capture | callee_local_address_false (UNKNOWN) |
| store-destination, global-root | guard_store_false |
| atomic-rmw-destination | guard_atomic_rmw_false |
| cmpxchg-destination | guard_cmpxchg_false |
| memintrinsic-destination | guard_memcpy_false |
| callee-scan | guard_callee_false |
| formal-mapping | guard_formal_false |
| formal-union | guard_formal_union_false |
| nondet-memory-exclusion | guard_progress_false |
| integer-range | guard_range_false |
| slot-assignment | header_slot_target_false |
| recurrent-range-limit | simple_path_oversized_false |

The formal-union twins call the same helper twice with distinct
destinations. Retaining just the first actual loses the counter that
reaches six. The integer-range test writes through a pointer allocated
before the loop. The slot-assignment test changes a slot before writing
through it. Skipping an oversized range makes distinct states of an
8192-byte array look equal and allows invalid simple-path pruning.

The safe atomic twins require an inconclusive step at bound six. The safe
recursion twin requires the explicit call-audit refusal. These tests
distinguish the intended limits from unrelated UNKNOWN results.

## Exploratory rows

Run `tests/check_guard_mutation.py` with positional names and the same
toolchain options as the target to investigate individual mutations.
The default run includes all 87 entries and fails on survivors. CI omits
67 unpinned entries. In particular, safety induction returns through
`inductionState` before the shifted-incoming refusal in `anyIteration`.
The shifted-pointer safety example still fails with that refusal removed.

The remaining new write mutations cover the invariant base check, the
slot size check, both inline assembly flags, malformed allocation and
free refusals, and the release flag. The malformed IR tests pin the
diagnostic because losing the refusal can still give UNKNOWN. The new
snapshot mutations also exercise pointer eligibility, missing access
plans, the total byte budget, suspended stack storage and slot provenance.

## Local checks

With LLVM 23.1.6 the full `--ci` check caught all 20 mutants on both
widths in 284.752 seconds. All 148 strict regression runs across the manifest
programs, guard tests and sequential-drop twin passed. A separate probe
of the 12 unpinned additions for header writes and repeated states plus
`shifted-incoming` found two verdict changes. Dropping `writes.unknown`
for assembly turned UNKNOWN into SUCCESSFUL, and omitting active local
storage turned a terminating example into a reported cycle. The other
11 mutations preserved their verdicts, including the two malformed calls
whose diagnostic expectations failed. The combined footprint experiment
also preserved FAILED on a separate pair of 4096-byte arrays.

Follow-up issues: #1718 (negative programs for surviving mutations),
#1719 (guards masked by other checks).
