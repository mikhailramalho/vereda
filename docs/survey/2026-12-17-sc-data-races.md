# Data races in finite SC executions

Issue #46 adds the opt-in data race check and the no-data-race property.
The property file selects only races, so an unrelated failed assertion
does not establish FALSE_DATARACE. BenchExec reports false(no-data-race).

## Encoding

For each shared access, a shadow flag can be set after its preceding
instruction and held until its access clock. For a worker's first
instruction the lower endpoint is its create. Main starts after clock
zero. Two flags can overlap exactly when each lower endpoint is strictly
before the other access. Encoding these inequalities directly avoids
additional shared cells and clocks. The SC order already includes the
program order of disabled instructions, which can be placed between
their neighbours. Inserting the flag operations only requires a gap
in the order, independent of the numerical distance between clock ranks.

Both guards must hold in one execution. The pair must name distinct
threads, the same object and overlapping byte ranges. At least one
access must write and at least one must be non-atomic. Failed compare
exchange reads count as reads. Paired balanced atomic regions, proved
common mutex ownership and ancestor accesses through the create site
exclude candidates early. The remaining checks use the full schedule,
so a join, mutex handoff or other synchronizing event between accesses
also separates their intervals. Counterexamples identify both sites.

This checks the existing finite sequentially consistent thread domain.
Unsupported storage, synchronization and weaker memory orders retain
the thread admission checks. A sequential prefix alone cannot certify
race freedom. Unresolved bounds still require further unwinding.

## Evaluation

The three NoDataRace-Concurrency shards of run 49973052952 at 47e6c214d
recorded unsupported-property errors on all 1,230 tasks. Their metadata
matches SV-Benchmarks eb5dbd4c217. I used each task's data model and
property file with incremental BMC and k-induction, which selects the
SC worker for threaded inputs. The smoke run allowed three seconds per
task. Results below separate the expected verdicts.

| Expected | Tasks | TRUE | FALSE_DATARACE | UNKNOWN | Timed out |
| --- | ---: | ---: | ---: | ---: | ---: |
| TRUE | 919 | 378 | 0 | 184 | 357 |
| FALSE | 311 | 0 | 111 | 141 | 59 |

All 489 definitive answers matched the nightly XML and task metadata.
The smoke run and the longer sample both used a 3,500 MiB address-space
limit. These are coverage measurements. The two runs have different
time limits and the sample does not estimate full-suite performance.

For a 100-second check, I selected three tasks from distinct benchmark
families in each combination of expected verdict and unresolved outcome.
The sample used the first distinct families to finish in each group
after shuffling the sorted task list with seed 46.

| Expected | Three-second outcome | Task | 100-second outcome |
| --- | --- | --- | --- |
| TRUE | UNKNOWN | 09-regions_21-arrayloop2_nr | UNKNOWN |
| TRUE | UNKNOWN | stack_longer-2 | UNKNOWN |
| TRUE | UNKNOWN | atomic-qual-struct-whole | UNKNOWN |
| FALSE | UNKNOWN | reorder_5-race | UNKNOWN |
| FALSE | UNKNOWN | per-thread-index-inc-race-2 | UNKNOWN |
| FALSE | UNKNOWN | arg-reused-struct-race | UNKNOWN |
| TRUE | Timeout | fib_safe-11 | Memory limit |
| TRUE | Timeout | rcu-quiescent-state | Timeout |
| TRUE | Timeout | popl20-figure1.wvr | Timeout |
| FALSE | Timeout | barrier-no-sense-reversal | FALSE_DATARACE |
| FALSE | Timeout | fib_safe-7-racy | Memory limit |
| FALSE | Timeout | 26_stack_cas_longest-1-race | Memory limit |

The 12 focused regression runs include positive controls for mixed
atomic and ordinary accesses, partial overlap and failed trylock.
Negative controls cover creation and join order, common locks,
exclusive paths, atomic regions and failed compare-exchange. A relaxed
atomic control requires UNKNOWN. All passed. Of 91 affected imports,
23 now run as CORE. The remaining 68 retain their FUTURE status.

Follow-up issues: none
