# Use the ordinary fallback when provenance expansion reaches its cap

The #809 candidate expansion in #836 initially included every object when
its 256-node array budget left a known tail unexplored. CI found that this
regressed 32_floppy from 36.98 to 135.09 seconds and lib_glob_append from
3.18 to 6.26 seconds. The extra candidates included unrelated private
objects, making their bytes subject to opaque-call havoc.

A subsequent version added an uncapped, memoized onlyExposed traversal to
prove that the remaining array held exposed IDs. It restored those two
fixtures, as measured below, but treated unexplained leaves as exposed
anyway. A stricter diagnostic variant rejected unexplained leaves; it was
not pushed. Neither version established a general invariant about stored
provenance, and the extra traversal defeated the ordinary search bound.

The review simplification removes that traversal, its memo and rollback
invalidation. Budget exhaustion uses precisely the same fallback as an
unexplained array: object zero and exposed objects, or the read marker
whose caller supplies that set. The normal walk still expands at most
256 distinct array nodes. It retains the existing memory-model assumption
that unexplained pointer reads range over exposed objects. This change
makes no broader proof of that assumption. Explicit known stores below
the cap still contribute their values, including private IDs.

The solver-backed unit covers stores, choices, unknown arrays and capped
explained and unexplained tails on ILP32 and LP64. Both capped tails must
include unrelated exposed objects and preserve unrelated private bytes.
Tests that depended on the removed cache and a different capped fallback
are removed.

Candidate recovery also makes bounds validation stricter. A pointer read
from a provenance array previously had no concrete candidates for the
bounds check. Safe and failing C twins now load a pointer from a symbolic
slot: index 1 into a two-element int array is valid, while index 2 must
report an array-bounds violation. Both pointer widths are tested. This is
an intentional behavior change beyond narrowing opaque-call havoc sets.

## Historical measurements before the review simplification

Both binaries use LLVM 23.1.6 and camada 0.27. The baseline is exact main
at ebbd4b6d; the corrected implementation extends #836 at cae9cc35.
Builds and suites use at most ten workers on CPUs 35-39 and 75-79.
Timing pairs reserve one physical core per pair, alternate build order,
and use each imported fixture's RUN flags.

| Fixture | Main wall s | Corrected wall s | Main peak MiB | Corrected MiB |
| --- | ---: | ---: | ---: | ---: |
| lib_glob_append, pair 1 | 7.22 | 6.92 | 160 | 172 |
| lib_glob_append, pair 2 | 7.02 | 6.92 | 162 | 172 |
| 32_floppy, pair 1 | 73.08 | 70.57 | 1483 | 1489 |
| 32_floppy, pair 2 | 72.78 | 71.97 | 1490 | 1507 |

Both builds prove lib_glob_append and report the expected failure on
32_floppy. The latter again has 321 symbols on both builds. Its walk takes
33.4-33.9 seconds on main and 33.7-34.1 seconds with the correction;
solving takes 36.5-36.7 seconds and 33.8-35.6 seconds respectively.
The capped PR's extra private-object havoc is absent. The glob correction
uses approximately 7% more memory than main while matching its time.

The eighteen-case guardrail uses seventeen archived ReachSafety tasks
from SV-Benchmarks f3feef51 with their YAML data models and unreach-call
property, plus uthash_SFH_test9-2.i with unlimited k steps and the default
host width. All verdicts match main. Combined CPU is 1665.70 seconds on
main and 1655.63 seconds with the correction, a 0.60% decrease. No task is
more than 5% slower; the largest archive memory increase is 6.1%.
These single paired screens establish no broad speedup.

The imported watchlist uses each fixture's RUN flags and a 200-second
wall limit, as does the archive screen. Wall times are seconds.

| Fixture | Main | Corrected | Verdict on both |
| --- | ---: | ---: | --- |
| 26_exStbKey | 3.31 | 3.21 | FAILED |
| 27_exStbFb | 132.83 | 127.83 | FAILED |
| 33_s3_srvr_blast_04 | 150.75 | 151.46 | FAILED |
| 11_cars | 24.13 | 24.33 | SUCCESSFUL |
| uthash, unlimited k | 103.41 | 97.70 | SUCCESSFUL |

An opposite-order uthash repeat takes 100.41 seconds on main and 98.90
seconds with the correction. Peak memory varies between 505 and 543 MiB
on main and between 519 and 543 MiB with the correction across the two
pairs. The archive's small file-46 gain also repeats: CPU 1.71 to 1.59
seconds in the screen and 1.52 to 1.44 seconds in the confirmation. These
small improvements are not the reason for the change; restoring the two
CI cases while preserving private-target soundness is.

The results above describe the previous implementation, not the review
simplification. Fresh validation against current main is recorded below.

Follow-up issues: #409.
