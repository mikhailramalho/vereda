# Check-free abort guard census (#973)

Context: [Actions run 47447603301][action].

[action]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301

One-off tooling inspected prepared IR from main 70bb764f with LLVM 23.1.6
and SV-Benchmarks 033f2a20. No verifier change or performance claim follows.
The rule requires a dominating branch outside loops whose rejected side
reaches bodyless abort through finite pure control, without calls or checks
or memory accesses. Only a diagnostic copy gets the kept-edge assumption;
original paths and exits stay intact. This is a lower bound for #973.

| Property | Rows | Prepared/audited | Loops | Unknown header counts |
|---|---:|---:|---:|---:|
| ReachSafety | 19570 | 19266 | 195264 | 59271 |
| NoOverflows | 9272 | 9272 | 19924 | 4484 |

Unknown counts require the summary's header/preheader/latch shape. These
are static loops, not reached-loop counts. ReachSafety excludes 294 file
caps, five CPU caps, one Clang diagnostic and four Clang crashes; all
successful preparations completed the audit. NoOverflows has no exclusions.

The rule occurs in 155 tasks. Per-loop refinement gives:

| Property | Guarded loops | Header shape | Unknown count | Task rows |
|---|---:|---:|---:|---:|
| ReachSafety | 197 | 97 | 17 | 14 |
| NoOverflows | 7 | 7 | 3 | 2 |

None of the twenty unknown counts recovers; no new summary is available.
The supplied parity example gains a count and summary. Checked, null-store
and looping exit controls receive no hint. No tooling is added to the repo.

Follow-up issues: #973 retains helper/return/outer-loop guards and any
implementation, preserving checks and #956's assumption-origin discipline.
