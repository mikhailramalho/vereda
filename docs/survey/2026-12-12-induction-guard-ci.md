# Checking k-induction guards in CI (#1130)

The earlier inventory had 85 mutations. Fourteen anchors no longer occurred
and four had multiple matches, including the two candidate sites. The old
cross-step anchor compared list sizes. The driver now compares candidate
contents and invalidates dependent retained steps. The replacement disables
that propagation at the comparison. Three refusal sites for loop nesting
and constant bounds have disappeared from the implementation. I removed
their stale rows and kept the surviving identifiers stable.

## What counts as evidence

Run `cmake --build build --target check-guard-mutation` after configuring.
The Tests workflow runs this target on main and on pull requests touching
the walker, analysis, driver, k-induction tests or audit machinery. Incomplete
file lists default to running the check. The target passes the configured
toolchain and dependencies to an isolated build. The copy contains only
build inputs and tests, so arbitrary sibling build trees stay out of it.
The controller builds both model libraries and a pristine verifier, tests
each distinct input, then rebuilds after exactly one substitution at a time.
It restores the copied file even on exceptions. A subsequent build must
therefore incorporate any restoration as well as its own mutation.

Every manifest row must have a unique anchor and a test file. A `baseline`
field enrolls a negative program in CI. Each RUN must satisfy its header
on the pristine copy and give the pinned FAILED or UNKNOWN. The mutant must
fail that same RUN with SUCCESSFUL. UNKNOWN is useful where a refusal or
unwinding obligation blocks a proof before the bug is in the base case.
It is the program's reachable error that makes SUCCESSFUL wrong.

The regression runner's opt-in strict mode requires one verdict and its
matching process status. A crash after printing a verdict, a timeout, a
build failure or a changed diagnostic cannot establish a false proof.
Previously the controller combined exit codes across RUN lines and compared
whole verdict lists. A failure on one run could mask an unrelated verdict
change on another. The new check pairs results by run. Logs and results
stay in the build directory's guard-mutation folder, and CI uploads them on
failure.

Rows without a baseline are hypotheses. Running the controller directly
with positional mutation names investigates selected rows. With no names
and no `--ci` it attempts the entire inventory and fails on survivors.
An exploratory verdict change can expose lost precision or a safe test
becoming provable. Neither observation suffices to enroll a negative test.

## New programs

The nondeterministic memory test constrains the next unsigned word to the
old word plus one. The fifth write reaches five. Omitting the destination
from the write set retains the initial zero at the arbitrary header.
The earlier test allowed an error immediately after one write, within the
step itself, so retaining the initial value could still expose the error.

The shifted pointer test initializes each node's link to itself. The
backedge adds one to the loaded pointer. A closure following only the
unshifted links stays at the first node, missing the fifth successor.
Both loops run five times and both safe twins check for six. All accesses
are in bounds, including the pointer comparisons.

## Which test fails for each guard the issue names

Each mutation below was applied alone to the sources, the binary rebuilt,
and every k-induction test of the vereda suite run on it (772 tests counting
each RUN line); the sources were then restored and the binary rebuilt. A
guard counts as killed when a program with a reachable error is reported
SUCCESSFUL on both its -m32 and -m64 runs. The first test named is the one
the manifest pins with a baseline, so CI repeats the check.

| Guard (manifest name) | Killing test | Others that also fail |
|---|---|---|
| candidate-entry | kinduction_inner_comparison_false | conditional_inner_start, enclosing_limit, nested_relational_reset false tests |
| candidate-after-havoc | kinduction_sequential_drop_false | independent_drop, batch_drop, avgpool, sequential_exit_range, finished_candidates false tests |
| candidate-ordinary-obligation | kinduction_sequential_drop_false | the same set |
| candidate-inner-entry (new) | kinduction_inner_comparison_false | nested_relational_reset, nested_bounded_callee_* false tests |
| candidate-inner-preservation (new) | kinduction_inner_comparison_false | inner_bounds_preservation_false, nested_relational_reset_false |
| cross-step-drop | kinduction_sequential_drop_false | affected_step_reset_unsafe, avgpool_false |
| claim-unwinding | kinduction_guard_unwinding_false (UNKNOWN) | inner_bounds_preservation, nested_dispatch, nested_bounded_* false tests |
| callee-capture | kinduction_callee_local_address_false (UNKNOWN) | local_or_unknown |
| shifted-incoming | kinduction_guard_shift_false | pointer_links_shift_unknown |
| nondet-memory-exclusion | kinduction_guard_progress_false | none |
| store-destination | kinduction_guard_store_false | 36 others, among them the callee and formal negative programs |
| atomic-rmw-destination | kinduction_guard_atomic_rmw_false | none |
| cmpxchg-destination | kinduction_guard_cmpxchg_false | none |
| memintrinsic-destination | kinduction_guard_memcpy_false | none |
| callee-scan | kinduction_guard_callee_false | the foreign_* false tests |
| formal-mapping | kinduction_guard_formal_false | guard_formal_union_false |
| formal-union | kinduction_guard_formal_union_false | none |
| global-root | kinduction_guard_store_false | the atomic RMW, compare-exchange, memcpy, callee and progress negative programs and 19 others |
| mapped-root-policy | kinduction_guard_formal_false | guard_formal_union_false |

Four guards had no test that fails:

- claim-recursion cannot be killed while inductionCalls refuses any
  recursion reachable from the step (call-refusal-03): no recursion check is
  ever claimed in an assumed iteration. With the refusal removed alone,
  kinduction_guard_recursion_false stays UNKNOWN on both runs; with the
  refusal and this guard removed, it is reported SUCCESSFUL. The manifest
  row now points at that test, so it becomes a negative program the day the
  refusal is lifted.
- candidate-base, the candidate check at each header of the base walk, is
  new in the manifest. Removing it gives no false proof: an assumed
  candidate must hold on the step's entry arrival and after one iteration
  from any state that satisfies it, which already makes it an invariant.
  The base check only refutes candidates sooner; without it
  kinduction_finished_candidates_safe drops from SUCCESSFUL to UNKNOWN.
- printf-n-destination and entry-once survived. Both are in the list of
  survivors that #1189 is closing with its own negative programs, so this
  change adds none for them.

The refusals in inductionCalls and anyIteration (call-refusal-*,
havoc-refusal-*), the remaining writes.cpp refusals and policies
(writes-refusal-*, extended-policy-*, copied-init, scalar-store,
memory-copy-*, printf-*) and the prefix and initialisation rows were not
mutated again here; they are #1189's survivors.

The seven older negative programs (store, atomic RMW, compare-exchange,
memcpy, callee, formal, formal union) changed from one default run at
`--max-k-step 8` to -m32 and -m64 runs at bound 6. That does not weaken them:
each still expects FAILED and rejects SUCCESSFUL. It is what keeps them
useful. With their versions on main, every one of the seven mutants is still
reported FAILED, because the larger bound lets the base walk fold the loop to
the error before the step can prove it; at bound 6 each mutant is reported
SUCCESSFUL. Their `EXPECT: Inductive step` line also matches "Inductive step
unavailable", which is what the store, atomic and compare-exchange programs
print: the step refuses a volatile or atomic destination as an object that
may hold pointers, and the base case finds the error. With the destination
out of the write set, that refusal goes away and the step proves the
program.

Each negative program now has a safe twin with the same write at -m32 and
-m64. The store and callee twins drop `volatile`, which would make the step
refuse the object, and are proved from value == i + 1; the formal, formal
union and memcpy twins keep value below 6, since the step does not relate a
value written through a formal or a copy to i. The atomic and
compare-exchange twins stay UNKNOWN because of that refusal, and the
recursion twin because of the recursion refusal; they only rule out a false
alarm. kinduction_sequential_drop_false gained a twin whose first loop keeps
x in [0,3]. Every new or changed C test was compiled natively with
`-fsanitize=address,undefined` at -m64 (this host has no 32-bit sanitizer
runtime; a plain -m32 build was run instead) against a harness whose error
functions exit with code 86: the false tests reach the error, the safe
tests exit 0, with no sanitizer report.

Follow-up issues: #1189 (negative programs for printf-n-destination,
entry-once and the other surviving rows, and rows for the guards the 8
December survey lists without one).
