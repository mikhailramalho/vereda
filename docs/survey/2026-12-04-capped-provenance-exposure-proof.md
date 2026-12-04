# Preserve private memory when a provenance walk reaches its cap

The #809 candidate expansion in #836 was correct but its capped fallback
was too broad. The initial local sample missed regressions subsequently
found by CI: 32_floppy increased from 36.98 to 135.09 seconds and
lib_glob_append from 3.18 to 6.26 seconds. These supersede the initial
screen's implication that no affected fixture became slower.

The 256-node array budget included every object when a known provenance
array remained unexplored. This preserved private targets hidden below
the cap, but also made unrelated private objects reachable by opaque
calls. Their known bytes were then flushed or havoced unnecessarily.
An uncapped diagnostic traversal confirmed that the capped tails in both
fixtures contained no private targets. The object tables nevertheless
contained five real private objects in lib_glob_append and thirty-one
in 32_floppy.

The capped walk now proves whether every known value in the remaining
array names an exposed object. Stores, array choices, constant fills,
projected value choices and nested selects are traversed as a shared DAG.
An unexplained symbol retains the existing exposed-only provenance
invariant. A private value or invalid constant prevents the proof and
retains the conservative all-object fallback. The normal candidate walk
still expands at most 256 array nodes.

The structural proof is memoized independently of path constraints.
Entries retain their terms, whose structure is immutable. Existing object
exposures do not change; appending an object cannot invalidate a successful
proof. Rolling back allocations clears the memo before IDs can be reused
with different exposure. The memo is allocated lazily. Tests hide an owned
private target below 300 stores, append an unrelated private object after
warming an exposed-only proof, and reuse an exposed ID for a private
object after rollback, on both pointer widths.

## Measurements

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

The full Vereda suite passed all 1521 configurations, with one existing
skip. The imported sample passed all 934 configurations.

Follow-up issues: #409.
