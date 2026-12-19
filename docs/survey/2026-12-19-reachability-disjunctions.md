# Reachability disjunctions and floating-point solver cost (#2245)

## Isolated regression

The global symmetric Or-chain folding changed the lib_lrint solver formula
without changing its verdict or walking cost. Against main at 8d015e971,
the SMT dump shrank from 4209 bytes and 30 defined constants to 3210 bytes
and 11 defined constants. This smaller representation nevertheless took
about twice as long to solve.

Replacing only Terms::lor with the main implementation restored a 6.57-second
wall time, compared with 13.04 seconds for the original PR build. The memory
rewrite, provenance metadata and walker folding admission remained intact
in that comparison. The three main runs had a 6.60-second wall-time median.
The regression is therefore a solver-sensitive change in equivalent Boolean
formula shape, rather than additional memory graph work.

## Correction

Ordinary Terms::lor now retains main's established Or-chain reductions.
Terms::joinGuards uses the symmetric reductions when merging reachability
conditions in Memory::pointers and Memory::havocCall. Both operations share
the same disjunction builder and preserve the represented Boolean condition.
The explicit graph operation keeps reverse-order join cascades compact
without changing ordinary floating-point verification formulas.

No guard is discarded or widened: every rewrite is Boolean-equivalent. The guarded provenance
DAG, absolute-address targets and deferred nondeterministic summary admission
are unchanged. Solver-backed unit checks compare joined guards against raw
Boolean disjunctions, in both operand orders, including cascades, absorption
and complements.

The final lib_lrint SMT dump is byte-for-byte identical to main's dump,
including its SHA-256 hash. The ten focused join, folding and suffix-summary
checks all pass without changing test expectations.

## Three-run lib_lrint result

| lib_lrint | Main | Final |
|---|---:|---:|
| Wall median (s) | 6.598 | 6.544 |
| Solve median (s) | 6.432 | 6.374 |
| Walk median (s) | 0.001 | 0.001 |

All six runs remain SUCCESSFUL. The solve-time doubling is removed, and walking
time is unchanged. The implementation does not inspect the input filename,
floating-point type, measured time or solver result to choose a rewrite.

## Three-run IR benchmark medians

| IR input | Main median (s) | Final median (s) | Verdict |
|---|---:|---:|---|
| 27_exStbFb | 2.054 | 2.303 | FAILED |
| 32_floppy | 34.012 | 33.731 | FAILED |

The modest 27_exStbFb overhead remains; 32_floppy is unchanged within run
variation. Each input preserved its verdict across all six runs.

## Regression validation

The named folding/summary/opaque/escape/library selection completed in
118.51 seconds under a 295-second limit: 1099 selected cases, 1057 executed
passes, 42 skips and zero failures. The folding and suffix-summary headers
remain unchanged, including their bound and summary-message expectations.
All four memcpy cases and the provenance unit pass. Sanitized witness replay
also passes with its native address-space exemption intact.

All 188 recorded review configurations retain their exact PR verdicts,
including 164 FALSE cases and 24 TRUE cases. The issue reproducer remains
SUCCESSFUL. No test header, escape guard or folding/summary admission rule
was weakened to obtain these results.

Follow-up issues: none
