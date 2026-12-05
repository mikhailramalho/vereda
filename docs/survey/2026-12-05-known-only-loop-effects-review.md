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

## Completed validation and environment blocker

Both Release builds completed with GCC 15.2, LLVM 23.1.6, camada 0.27 and
mimalloc 3.7.0 on CPUs 10-19. The final focused group passes all 17 tests,
including the original Int-only memory/root negatives, both ABI versions
of the full TRUE regression and the live deep-call test.

Broad validation is not complete. Before the probe builds and broad C
suite could run, the LLVM 23 symlink and release prefix used by both builds
disappeared. The diagnostic probe's first unversioned CMake lookup fell
back to LLVM 21 and failed to compile; no probe result from it is accepted.
The corrected probe configuration explicitly requires LLVM 23 and fails
while that installation is absent. The completed product builds and
focused evidence are preserved. Parent notification also failed twice
because its local MCP HTTP service was unreachable; a replacement toolchain
path or restoration was requested.

Pending checks are the full own suite, active imported loop cases, seven
actual transition probes, bounded before/after controls for the six
known-only allocation/lifetime tasks, and a clean paired historical 18
against integrated main. No new performance or corpus-answer claim is
made while these checks are pending.

The six historical census task IDs are 689, 997, 1138, 1139, 2310 and
2424. Original fixture revision is
`55691fcec091b80732d047a59aca1a37ac2453c8`. A fresh upstream HEAD lookup
still returns `033f2a20c9384f79225e98d060a7b3719d5a66e7`, the same
revision as the previous 831-file dependency audit, which found no selected
dependency changes. The original 379-task results remain historical;
they have not been rerun for this review revision.

Follow-up issues: #916, #948, #376, #377. This revision does not start a
new implementation scope.
