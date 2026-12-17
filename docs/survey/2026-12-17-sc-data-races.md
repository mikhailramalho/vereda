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

The initial 12 focused regression runs include positive controls for mixed
atomic and ordinary accesses, partial overlap and failed trylock.
Negative controls cover creation and join order, common locks,
exclusive paths, atomic regions and failed compare-exchange. A relaxed
atomic control requires UNKNOWN. All passed. Of 91 affected imports,
23 now run as CORE. The remaining 68 retain their FUTURE status.

## Matched ESBMC tasks

I joined the correct no-data-race rows of ESBMC run 49031572327
(4f76b59af) to Vereda run 49973052952 by task name. I checked each
status and CPU time against the two original ESBMC XML reports and
verified that input file names and expected verdicts agree on the
intersection. Two TRUE tasks, parallel-misc-5.wvr and
popl20-proofs-counter-add-4-semi-Q67.wvr, were absent from the nightly.
Both Concurrency and Huawei-Concurrency-Challenges reported the same
FALSE task, caslock, so I counted it once. This leaves 710 distinct tasks
from 713 rows, selected for ESBMC success.

I ran Vereda 4d86c6bb9 with a 100-second wall limit per task and a
6 GB address-space cap. These limits differ from BenchExec CPU-time
and resident-memory accounting, so the results measure coverage on
this intersection and do not give a speed comparison.

| Expected | Tasks | TRUE | FALSE_DATARACE | UNKNOWN | Timeout | Memory limit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| TRUE | 516 | 390 | 0 | 54 | 69 | 3 |
| FALSE | 194 | 0 | 110 | 74 | 4 | 6 |

All 500 definitive verdicts agreed with the metadata. Examples of
admission failures include unmodelled output calls, aliased thread
handles and unresolved mutex initialization.

## Review controls

An atomic instruction and a plain instruction inside a verifier atomic
region are each atomic. Combining two separate pairwise tests originally
missed this case and gave a spurious FALSE. Testing atomicity separately
for each access corrects the verdict. The static nesting proof covers
balanced regions, and the verifier lock identifies regions spanning
helper calls. Removing protection from either side gives FALSE.

A race violation uses [YAML 2.4](https://gitlab.com/sosy-lab/benchmarking/sv-witnesses/-/blob/main/user-guide/Witness-Format.md#no-data-race).
The last segment contains two follow targets with unrestricted thread
selection. Even identical sites remain two targets, so a validator must
find two distinct threads. The front end uses Clang statement and full
expression spans to translate LLVM instruction columns. For example,
an assignment's debug location can point at the equals sign. Without
source mapping, the IR path omits the optional column. This may be
ambiguous on lines containing several statements.

After review I repeated the 122 distinct tasks that produced FALSE
across the smoke run, sample and matched comparison, using the longer
budget. All 122 still produced FALSE, including all 110 from the matched
comparison. [WitnessLint](https://gitlab.com/sosy-lab/benchmarking/sv-witnesses/-/tree/3863cda/linter)
2.4.1-dev accepted all 122 violation witnesses. Linting checks the
format and source positions. It does not replay the conflicting accesses.

I also reran six matched tasks mentioning both verifier atomic regions
and C atomic APIs. Two returned UNKNOWN and four timed out. The complete
710-task table describes the pre-review revision. The review rerun was
limited to these two groups and the focused regressions.

Follow-up issues: none
