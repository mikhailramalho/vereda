# End escaped stack objects when an invocation returns

Issue #844 reports a successful valid-memsafety result after dereferencing
an uninitialized automatic variable whose function has returned. The same
program fails correctly when the declaration initializes the variable.
Both prepared modules retain the caller's volatile load and dereference
check. Only the initialized declaration has LLVM lifetime markers.

The walker previously ended stack objects only at lifetime.end. Its return
states retained objects without an end marker. Function return is itself a
lifetime boundary, so the repair belongs in the walker rather than in an
attempt to reconstruct source scopes from missing markers.

Each invocation now keeps the object identities of its mortal allocas and
captured byval argument copies. Each return ends those objects in its own
memory snapshot. Recording identities rather than alloca instructions keeps
recursive invocations and renewed loop objects separate. The existing frame
copies also preserve this list in suspended calls and incremental checkpoints.
The existing mortal filter continues to omit locals whose addresses cannot
outlive them, avoiding dead-array stores for every temporary.

## Correctness checks

The baseline was main ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4. The measured
implementation was 4710ffd, built with LLVM 23.1.6 and camada 0.27 using
RelWithDebInfo, downloaded dependencies enabled, installed LLVM and camada
paths, and mimalloc 3.7.0 sources. All targets were built.

The returned uninitialized scalar and byval aggregate cases report
SUCCESSFUL on the baseline and FAILED with the repair, in both data models.
A further byval case returns uintptr_t and reconstructs a pointer in its
caller; it has the same baseline failure and repaired expired-pointer check.
Its prepared IR retains ptrtoint and inttoptr without callee lifetime
markers. The existing capture filter already includes this address escape.
Initialized scalar counterparts fail correctly on both revisions.

Sibling return paths, globally saved addresses, recursive calls, repeated
calls in a loop, live caller objects and incremental checkpoints have guard
tests. The unreach-call-only variants remain successful. These guard tests
also pass on the baseline; they are not additional baseline failures.

All 1,532 then-registered own-suite runs passed, with the existing
path_facts_late_branch skip. Both additional byval integer-address runs
passed separately. The imported sample selected with -LE vereda and
-I 1,8000,7 passed all 934 runs, retaining existing skips, in 41.76 seconds
under a 300-second overall limit.

## Performance checks

Pairs used one worker per physical core on CPUs 20 through 24. Each pair
ran both binaries on the same core, alternating their order by task. Each
run had a 200-second wall limit and a 6 GB address-space limit. No build or
full-suite run overlapped the measurements.

The 17 archived SV-Benchmarks guardrails used revision f3feef51, each YAML
data model and unreach-call. The eighteenth was uthash_SFH_test9-2.i with
unlimited k steps and the default host width. All verdicts agreed and all
runs completed within the limit. Across the 18 pairs, wall changes ranged
from -5.4% to +4.9%. The largest RSS increase was the eighteenth case:
482,816 to 527,388 KiB (+9.2%), with wall time 69.38 to 67.87 seconds.
These measurements do not establish a general speed improvement.

The direct watchlist used each imported test's own RUN flags, including its
existing pointer-check settings. Times below are seconds.

| Test | Baseline | Repair |
| --- | ---: | ---: |
| 27_exStbFb | 137.94 | 132.74 |
| 26_exStbKey | 3.61 | 3.81 |
| 32_floppy | 84.10 | 83.39 |
| 33_s3_srvr_blast_04 | 148.45 | 154.56 |
| 11_cars | 24.73 | 25.33 |

The key case was the only wall increase above 5%. Two repeated pairs on
CPU 20 reversed the initial order, then reversed it again. Their baseline
and repair wall times were respectively 3.71/3.71 and 3.61/3.61 seconds;
the initial increase did not persist. All watchlist verdicts agreed, and
its largest RSS increase was under 1%.

The full CI regression run found six imported fixtures whose recorded verdict
changed from SUCCESSFUL to the intended FAILED. Promote github_286_2, whose
expectations now all match. The five github_8691/github_8709 alloca escape
fixtures retain their exact ESBMC property/location expectations and FUTURE
mode: their accesses are now rejected, but Vereda reports expired stack
objects rather than ESBMC's invalidated-dynamic-object diagnostic. Refresh
the recorded verdicts without weakening those expectations. A targeted run
of all six then passes or skips as appropriate.

Follow-up issues: #849 (imported alloca diagnostic normalization).
