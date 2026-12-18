# What the no-trace test rejects on the Dec 18 timeouts

For #1968, most timed-out tasks do encounter a loop that #1978 rejects.
But the same is true of correct results **when the walk reaches the
check**. The event counts point to a few expensive polling shapes and a
large group of ordinary work loops. They provide little evidence that
supporting a local retry counter alone would change many results.

## Population

Use the full [Dec 18 nightly](https://github.com/mikhailramalho/vereda/actions/runs/50214903196)
at 89c52dcaf, started 03:09 UTC, with incremental BMC and k-induction.
Of 39,201 task/property runs, 8,108 timed out. Restrict to the four
Concurrency sets. Their 3,174 runs included 948 timeouts on 402 YAML
tasks, 1,963 correct results, 166 unknowns, 96 out of memory and one
other error. The timeout counts were 287 data race, 240 reachability,
231 overflow and 190 memory safety. The later
[Concurrency rerun](https://github.com/mikhailramalho/vereda/actions/runs/50299555497)
had a different revision and 966 timeouts. Keep it separate.

The nightly limit was 60 CPU seconds. Of the 948 timeout logs, 506
ended at walking main and 442 at solving. The walk includes solver
queries. The last line alone cannot identify the bottleneck.

## Fixed-bound comparison

Replay the nightly inputs at unwind 3. Count one pair per task and property.
The denominator for each row is the number reaching the SC encoder.

| Nightly outcome | SC ledgers | Reached check | Any rejection | Any acceptance | Median events | Rejected loops emit over half |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Timeout | 943 | 941 | 941 | 62 | 460 | 527 |
| Correct | 1,518 | 417 | 404 | 52 | 248 | 152 |

The five missed timeouts were elimination-backoff stack variants.
445 correct pairs finished the local run without an SC ledger.
Treat missing ledgers as unmeasured. Among the measured pairs, a
rejection occurs in 99.8% versus 26.6%. Restricting to pairs reaching
the test changes that to 100% versus 96.9%. On the 35 YAML tasks with
both outcomes across properties, all 73 timed-out and all 39 correct
pairs encountered rejections. Their median per-pair shares of events
from rejected loops were 21.2% and 23.1% respectively.

Across timeout pairs, rejected loops directly emitted 312,122 of 577,761
events (54%). Weaver alone contributed 246,795 of those rejected-loop
events across 404 pairs. Excluding Weaver, the median per-pair share
drops from 60.2% to 19.8%. Among the 936 timeout pairs measured at both
bounds, the median ratio of events at seven to events at three is 2.12.
At seven, rejected loops emitted 968,894 of 1,771,454 events. A single
ledger contains guarded alternatives and local markers as well as byte
accesses. Its size is neither an executed instruction count nor a measure
of the time a solver will need.

## Rejections and actual retries

At bound three the first rejected condition per loop was a changed
header PHI in 762 timeout pairs, a call outside the permitted latch shape
in 210, nested loops in 142, a synchronization target or read check in
93, another unsupported instruction in 44, a load outside the allowed
global shape in 30, exit placement in eight and the synchronization
shape in three. A pair may have multiple loops and count in several
groups. Fifteen pairs had a rejected loop containing a direct condition wait.

A deliberately broad filter takes rejected leaf loops whose sole exiting
block branches on a value derived from a global load. It finds 262 pairs.
Of these, 196 include a constant-step local counter in that loop and 216
a store based on a global address. A global can hold the initial work
limit. The counter subset has 190 Weaver pairs, three handover-ownership
pairs and three unwind3-100 pairs. Reviewing their source headers showed
counted loops such as `for (i = 0; i < rounds; i++)`. I found no simple
`while (!ready) retries++` in this subset. The filter misses indirect
loads, PHI-mediated predicates, multiple exits and calls. It does not
prove a variable is shared or that a store lies on a failed iteration.

These no-data-race cases in pthread-protocols illustrate the distinction.
Each fraction counts only the indicated loop instructions over all
events in that ledger.

| Task | Loop | Bound 3 | Bound 7 |
| --- | --- | ---: | ---: |
| entry-dijkstra | Both inner retries write shared control flags | 612 / 788 | 3,332 / 3,732 |
| mutex-peterson | Two empty short-circuit polls rejected on exit shape | 216 / 482 | 1,176 / 1,786 |
| event-stop-ack | Short-circuit stop acknowledgement | 36 / 205 | 84 / 413 |
| lock-ttas-backoff | Rejected local delay counter | 0 / 440 | 0 / 1,168 |

In lock-ttas-backoff the inner flag poll passed the static test. At bound
three it emitted 108 events. The outer retry loop added 108 and the
worker loop 198. The counter itself added none. In entry-dijkstra a
failed pass can update both a control flag and the turn. Dropping that
pass would change the states another worker can see. Short-circuit polls
offer a narrower target for a no-trace extension. The retry writes need
a different argument about interference.

## Reproduction

Use the nightly `results` artifact (17223431482), SV-Benchmarks
eb5dbd4c217, and a disposable source tree at 89c52dcaf. From that tree
set `survey` to the absolute path of [the measurement files](2026-12-18-await-timeouts/).
Use the project's normal LLVM 23 release build configuration. The local
compiler was LLVM 23.1.6 and the nightly used 23.1.8. The probe ran on
archived sources, so CMake's version banner inherited the outer checkout.

```sh
git apply --unidiff-zero "$survey/probe.patch"
cmake --build build --target vereda models -j10
cp "$survey/stop-at-ledger" build/
taskset -c 30-39 python3 "$survey/measure.py" "$archive" "$sv_root" "$clang" > records.jsonl
```

The script uses each log's data model, property and input. It substitutes
a fixed unwind for the nightly bound schedule and stops before encoding
the first ledger. The eight-second local limit and 4 GiB address-space
cap bound measurement costs. No local timeout is used to classify a
nightly result. Filter for non-null `events` before aggregating.

The probe records the first static failure and seven bits per loop in
function, loop-number and source-line order. The bits record a PHI
updated by adding or subtracting a constant, a global-based store, any
store, a global-based load, compare-exchange, a direct condition wait,
and the global-load exit filter. It counts the event vector's growth
around each visited instruction under its innermost loop. This excludes
separate callee work and avoids counting nested instructions twice.
The ledger is measured before byte coalescing. At bound three, two
synthetic checks with an atomic ready flag produced the same results at
32 and 64 bits. A retained retry counter failed on the PHI and contributed
18 of 40 events. Replacing that body with an atomic store failed on the
instruction check and contributed 36 of 52.
