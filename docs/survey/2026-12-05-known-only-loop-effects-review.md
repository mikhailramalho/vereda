# Known-only loop effect compatibility review

This revision addresses review of PR #955. It preserves the published
`f319b1c7367f21ec95d9016751322859bc6a4044` history and integrates main
`bf0c420e2468e5322e7f45373c41138a68ba097f` with an ordinary merge,
`5e513eaa869fb344ac2811df57d85ede7a4d4da1`. The original checkout and
measurements were preserved.

The original strict scan rejected allocation/lifetime effects before it
knew whether the loop needed an unplaced pointer root. This could reject
a previously supported known-only transition. Its rejection did not show
up as a changed answer in the original 379-task experiment, but a small
full-verifier regression demonstrates the compatibility loss:

```c
unsigned n = __VERIFIER_nondet_uint(), total = 0;
for (unsigned i = 0; i < n; ++i) {
  int a[4] = {1, 2, 0, 3};
  unsigned j = 0;
  while (a[j])
    ++j;
  total += j;
}
```

The memory-dependent inner scan requires walking. The symbolic outer
count requires the arbitrary-iteration transition. Exact integrated main
proves TRUE for ILP32 and LP64, as does the revision. The published PR
retains the outer unwind check and returns UNKNOWN with max-k-step 8.
The committed regression pins that configuration and requires Walking,
VERIFICATION SUCCESSFUL and TRUE. A variant passing the array to a helper
did not isolate this regression: both old binaries returned UNKNOWN, so
that variant is excluded from the claimed compatibility proof.

## Policy and API

There is now one `loopWrites` API and one scan. The unused non-strict
`writtenObjects` API and its boolean policy branch are removed. The scan
collects every known object, unplaced root, scalar/copy flag and deferred
extended-effect rejection before selecting a policy.

Known-only loops retain their existing local, allocation/free, lifetime
and readonly-call handling. A later unplaced write activates the complete
strict policy, including effects seen earlier in the scan. Capture queries
for callee locals and the iterative recursion check run only in that
extended case. Defined callee bodies are scanned rather than bypassed
based solely on a memory-function name.

The walker also applies the copied-initialization rejection only to the
extended case. Complete runtime Int-only root validation, invariant/current
frame checks, guard handling, staging before mutation, deduplication and
old-or-fresh initialization remain unchanged. This does not add pointer
contents, callee-formal mapping or allocation/lifetime support to the
extended transition.

The deep-call test now uses the live API on a 100,000-function graph for
both known-only and extended writes. Transition controls distinguish
known-only local/lifetime, malloc/free and readonly effects from the same
effects before a later unplaced write. Additional controls retain the
extended private-callee capture proof and escaping-local rejection, atomic
copy rejection, copied-initialization rejection and pointer-content
fallback.

## Validation after restoring the toolchain

The original focused group passed all 17 tests, including the Int-only
memory/root negatives, both ABI versions of the full TRUE regression and
the live deep-call test. The worktree move temporarily removed the LLVM
prefix; that setup failure did not supply any verification evidence.

After restoration, a fresh rebuild passes the full own suite: 2070 tests
pass and three existing tests skip, with no failures in 103.28 seconds.
All 79 active imported loop tests pass. Seven actual corpus transition
probes construct the expected head transitions using the rebuilt library;
exact-main probe results are retained alongside them.

Six known-only allocation/lifetime tasks were also compared at unwind 3.
Four pairs report UNKNOWN on both binaries. Two driver pairs exceed the
30-second wall limit on both sides and remain censored. The first harness
incorrectly required every run to complete with exit 0 or 2; its assertion
failure is retained, and normalized paired outcomes are recorded separately.
No answer or resource claim is inferred from the censored pairs.

The clean paired historical 18 against integrated main completes all 36
runs, with matching verdicts (ten FAILED and eight SUCCESSFUL per binary),
no errors or cutoffs, and no repository-margin flags. Aggregate CPU is
1273.57 seconds on main and 1272.86 seconds on head; this is descriptive,
not a speedup claim. The largest CPU increase is case 2, 4.09 percent.
The largest RSS increase is case 18, 26.18 MiB or 5.25 percent. No extra
reverse matrix was needed for these observations.

Inputs come from /home/mgadelha/tools/sv-benchmarks; all 18 source blobs
match the historical f3feef51 revision. Actual affinity files verify the
recorded cores 30-32 for both variants. Product source, verifier and model
hashes remain unchanged after timing. The original 379-task results remain
historical and are not reused as a current-main comparison.

The table uses the frozen manifest's IDs. Full source names, exact flags,
wall times, per-run affinity and raw output are retained under
build/validation916-review/historical18. CPU is seconds; RSS is MiB.

| ID | Main CPU | Head CPU | Main RSS | Head RSS |
|---|---:|---:|---:|---:|
| 1 | 99.88 | 99.03 | 776.98 | 775.45 |
| 2 | 86.45 | 89.99 | 777.05 | 772.70 |
| 3 | 100.44 | 99.30 | 770.70 | 762.99 |
| 4 | 91.93 | 91.45 | 802.39 | 800.09 |
| 5 | 104.74 | 104.30 | 288.92 | 294.73 |
| 6 | 102.85 | 100.99 | 309.81 | 305.24 |
| 7 | 99.89 | 98.85 | 236.11 | 236.63 |
| 8 | 100.07 | 101.46 | 878.17 | 885.19 |
| 9 | 1.32 | 1.33 | 138.24 | 138.29 |
| 10 | 0.85 | 0.87 | 127.10 | 127.68 |
| 11 | 113.49 | 112.58 | 269.34 | 256.67 |
| 12 | 7.34 | 7.39 | 167.64 | 165.46 |
| 13 | 100.60 | 100.50 | 681.04 | 690.12 |
| 14 | 8.82 | 8.82 | 172.76 | 164.12 |
| 15 | 82.10 | 81.84 | 325.38 | 326.04 |
| 16 | 8.13 | 8.05 | 131.79 | 131.11 |
| 17 | 72.50 | 72.39 | 734.77 | 740.72 |
| 18 | 92.17 | 93.72 | 498.27 | 524.45 |

An unpublished combination with #944 builds and passes seven targeted
tests, including both new test registrations, the static-proof driver
boundary checks, the live deep-call test and both local-array CLI runs.
The only text conflict is tests/CMakeLists.txt; retaining both independent
registration blocks resolves it. The resolved file and hash are retained
in build/validation916-review/integration944-resolution. Neither PR is
stacked on the other.

The six historical census task IDs are 689, 997, 1138, 1139, 2310 and
2424. Original fixture revision is
`55691fcec091b80732d047a59aca1a37ac2453c8`. A fresh upstream HEAD lookup
still returns `033f2a20c9384f79225e98d060a7b3719d5a66e7`, the same
revision as the previous 831-file dependency audit, which found no selected
dependency changes. The original 379-task results remain historical;
they have not been rerun for this review revision.

Follow-up issues: #916, #948, #376, #377. This revision does not start a
new implementation scope.
