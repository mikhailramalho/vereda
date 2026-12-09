Issue #1151 changed symbolic-length havoc of objects stored as elements.
writeRange now accepts element objects for havoc when both the destination
offset and length are aligned to the element width. It checks every candidate
object before changing the state. Each destination becomes one Terms::lambda
over its element index. The body assembles the fresh bytes of one element.
The range guard selects that element or the previous element. It also checks
the destination object, so other objects retain their contents.

The fresh byte array has no constraints. Distinct bytes of different elements
have distinct indices, so every combination of element values remains possible.
Element objects hold integer provenance. Their scalar provenance stays intact.
Unaligned ranges, mixed-size writes and field objects retain the byte fallback.
Fills, copies and the constant-size havoc path were not changed.

Measurements used array_4.i from sv-benchmarks/c/loop-acceleration with the
unreach-call.prp property and -m32. Commands ran on CPUs 70-79.
The step runs used --incremental-bmc --k-induction --max-k-step 41.
Every bound from 1 through 41 was checked with the retained solver.
Both runs returned UNKNOWN at bound 41.
The sum of Inductive step solving time was 61.404 s before and 2.300 s after.
The largest step solve was 47.910 s at bound 3 before and 0.110 s at bound 40 after.
Reported peak memory was 930 MB before and 59 MB after.
Total verifier time was 61.566 s before and 2.663 s after.
The per-bound measurements are in scratch/step-times.csv and the raw logs
are scratch/repeat-before-step.log and scratch/repeat-after-step.log.
These step measurements ran after testing, without a concurrent build.

Base-only incremental runs with --k-step 2 --max-k-step 1025 reached bound 1025.
Three alternating before/after pairs all returned SUCCESSFUL.
Median total time was 4.678 s before and 4.609 s after.
Before times were 4.670, 4.678, 4.699 s.
After times were 4.609, 4.670, 4.608 s.
Peak memory was 69-71 MB across these runs.
The raw logs are scratch/base-repeat1-*.log through scratch/base-repeat3-*.log.

Four C regressions run in both 32-bit and 64-bit mode. The induction pair
checks a nondeterministic prefix while preserving the last element and another
object. The explicit symbolic-length pair chooses between two element arrays
and preserves both ends. Both false variants still find a particular value.
All eight new runs passed. All four C examples ran with ASan and UBSan using
concrete verifier builtin stubs. Leak checking was disabled because ptrace
is unavailable in this environment. No sanitizer errors were reported.
The Vereda suite ran 3475 tests: 3470 passed and 5 were skipped.
Two initial harness failures passed after correcting the copied binary's model
path and preserving process groups in the timeout wrapper. The rerun log is
scratch/ctest-harness-rerun.log. No test failures remain unresolved.
The kinduction selection passed 193 tests and skipped 27, with no failures.
The summar|array|loop selection passed 621 and skipped 368, with no failures.
CTest used -j8 with four scheduler slots per test and a two-slot verifier lock.

No solver renewal, seeds, verifier budgets or size heuristics were added.
Follow-up issues: #1153 (symbolic-length fills and copies of element
objects, and field-partition objects, keep their byte paths).
