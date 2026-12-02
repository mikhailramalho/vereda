# Reverse conjunction-spine lookup did not improve ECA (#653)

Recorded 2026-12-02. Not adopted.

## Candidate

Main at 696766e0 checks whether land(a, b)'s right operand is already on
the left operand's conjunction spine. The experiment adds the reverse
lookup only when a is Not and b is And. It folds !p && (p && q) to false
and !p && (!p && q) to the existing right operand. The opposite argument
order already uses the original lookup. No inner-conjunction traversal,
negated-conjunction expansion, new terms on misses or path facts are added.
The existing 64-step spine bound applies.

This is the smallest part of the broader conjunction searches rejected
in #681, tested on its own for #653. New Boolean-fact unit cases
fail on the parent and pass with the candidate. They cover contradictions,
redundancy, both orders, unrelated literals and a conjunct beyond the scan
bound; independent raw solver conjunctions check the folded cases.

## Validation

The 1,352-test Vereda suite completes without failures, with the existing
path_facts_late_branch KNOWNBUG skip. All 6,537 imported tests complete
without failures: 3,043 executed and 3,494 skipped.

A clean tests/bench.py comparison reports no regressions. Wall seconds:
32_floppy 73.54 to 73.57, github_10063_heap 17.70 to 17.85 (both UNKNOWN),
lib_expf_false 5.73 to 5.69, lib_sinf_false 5.15 to 5.16,
mem_store_chain_reads 8.37 to 8.27, and github_302 7.21 to 7.19.
These samples alone do not demonstrate a benefit.

## Full ECA comparison

The baseline binary is main 696766e0; the candidate adds only the reverse
conjunction-spine lookup to that baseline.

All 1,263 ECA tasks, sv-benchmarks f3feef51, LLVM 23.1.6, camada 0.26,
RelWithDebInfo, BenchExec 3.37, incremental BMC, 60 s CPU and 4 GB per task.
The baseline ran first, then the candidate, with immutable binaries.
Both used 40 workers pinned to logical CPUs 20–39 and 60–79.
This shares physical cores between workers; absolute numbers are not
comparisons with CI or earlier runs with other worker counts.

Forty 4 GB reservations exceed the memory on the selected socket.
A benchmark launcher changes only BenchExec's memory-bank assignment:
each worker may use every memory bank allowed by its cgroup (nodes 0 and 1).
Core assignment, per-task limits and the installed BenchExec package remain
unchanged. Both binaries use the same setting.

| Metric | Baseline | Reverse lookup |
| --- | ---: | ---: |
| Correct | 142 | 139 |
| Wrong | 0 | 0 |
| Timeout | 1,121 | 1,124 |
| Out of memory | 0 | 0 |
| Total CPU seconds | 71,160.4 | 71,218.1 |
| CPU seconds on 139 common correct tasks | 2,926.7 | 2,965.7 |

There are no gained tasks and three lost tasks: Problem12_label20,
Problem12_label30 and Problem12_label38. Their baseline CPU times are 54.29,
50.91 and 46.92 s; each candidate run reaches the 60 s limit. Common-task
CPU increases 1.34%. There is no gain: three near-limit tasks are lost and
common-task CPU rises slightly, within this machine's noise. Some individual
tasks improve, but the aggregate does not establish a win. No code PR is
opened for this candidate.

## Measurement limits and decision

BenchExec reports global swapping warnings and warns about shared hardware
threads. Sampled benchmark cgroups have zero peak swap and zero major faults;
long completed runs have wall time close to CPU time. These observations
separate this run from an earlier CPU-starved attempt, but do not establish
an interference-free machine. The earlier contaminated run and an interrupted
20-worker run are excluded entirely from the table. Small timing differences
and cutoff changes are not treated as stable regressions or speedups.

The initial instrumented 35-task sample reduced rooted Not(And)/Not(Or)
branch-side-dead occurrences from 2,660 to 2,196 and safe checks from 1,807
to 1,448. Those progress-dependent counts are not performance evidence.
The full ECA result shows why fewer missed folds alone is insufficient.

Decision: retain the measurement and proof tests as experiment records,
not the production change. Next try the small-Boolean-condition evaluation
under a neighbouring constant equality, separately from this lookup.
The remaining SAT-level correlations are not addressed by this experiment.

Investigation: #653; no additional follow-up work is planned.
