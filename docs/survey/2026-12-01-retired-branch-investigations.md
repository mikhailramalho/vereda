# Results retained from retired investigation branches

Recorded 2026-12-01 against main at f57c39e2. This entry preserves the
results needed to retire the old experiment and diagnostic worktrees.
It records historical measurements, not new runs against this main.
No experimental production code is proposed here.

## Disposition

| Branch or diagnostic | Result | Disposition |
| --- | --- | --- |
| `perf/547-disjunction-bounds` | General disjunction hulls did not improve the full ECA comparison after #672. | PR #674 closed without merging; #547 closed. |
| `investigate/596-branch-facts` | Several local fact losses were fixed; general path correlations remain. | Production changes landed through #672; #596 closed. |
| `scratch/596-decided-guards` | Detailed branch facts and SMT dumps classified those losses. | Diagnostic only; findings retained below and in the existing #596 survey. |
| `perf/598-periodic-path-checks` | Initial small-sample gains did not survive wider measurements. | PR #634 closed without merging; #598 subsequently closed as not planned. |
| `scratch/598-guard-log` | Oracle replay separated whole-path pruning from pruning one branch side. | Diagnostic only; oracle replay is not a production optimization. |
| `scratch/651-decided-guards` | Opaque Boolean patterns were native floating comparisons. | Diagnosis landed in #657; fixes split into #659, #660 and #662. |
| `scratch/578-current-base` | Combined an old main with the pre-merge #669 read fold for comparisons. | Temporary baseline, with no independent implementation to retain. |

## #547: general bounds from disjunctions

The prototype narrowed each alternative in a private overlay, joined its
numeric bounds with an interval hull, retained only common exclusions, and
intersected the result with outer facts. A missing term on one alternative
could use an existing outer bound, but could not inherit a sibling's tighter
bound. It covered a holding Or, a failing And, and Boolean choices, including
the corresponding data choice. Solver-backed unit tests exercised those
cases and both arm orders with pre-existing outer bounds.

The initial limits of 16 splits, depth eight and 32 facts per alternative
were too expensive. On ECA Problem12_label51 at unwind three, formula
construction increased from 1.08 to 1.67 s, and the formula grew from
429,439 to 432,551 bytes. The retained prototype used four shared splits,
depth four, a 32-node connective cutoff and 16 facts per alternative.
The finite-constant alternative analysis from #596 remained the fast path.

With these tighter limits, the same ECA dump took 1.057 to 1.072 s and
grew from 429,439 to 431,141 bytes (23,878 to 23,898 parenthesized nodes).
Other completed hardness and hardware dumps in the six-task sample were
unchanged; ridecore hit the 30 s CPU limit on both builds without a dump.
These are construction measurements, not end-to-end solving results.

The early local benchmark looked neutral: mem_store_chain_reads wall time
8.32 to 8.32 s, github_302 7.98 to 7.96 s, and 32_floppy 72.39 to 71.87 s.
The 1,180-test Vereda suite had no failures and one expected skip; an imported
sample had 52 passes and 55 skips. Those results justified broader testing,
not adoption.

After integration with #672, the decisive comparison used all 1,263 ECA
tasks, BenchExec 3.37, 60 s CPU and 4 GB per task, 30 workers on logical
CPUs 0–19 and 40–59 of one socket. The recorded base was 2f5cff06 (#672)
and the head was cf4c8503 (#547):

| Result | Base | Disjunction prototype |
| --- | ---: | ---: |
| Correct | 143 | 143 |
| Wrong | 0 | 0 |
| Timeout | 1,119 | 1,120 |
| Out of memory | 0 | 0 |
| Other | 1 | 0 |
| Total CPU seconds | 70,559 | 70,652 |
| CPU seconds on 132 tasks solved by both | 1,993.7 | 2,053.9 |

Eleven tasks were gained and eleven lost, with the changed tasks near the
60 s cutoff. CPU on common solved tasks increased 3.0%. The final local
benchmark reported no regressions under its thresholds, but individual
numbers were mixed: github_10063_heap wall time 28.51 to 20.62 s (UNKNOWN),
lib_expf_false 9.07 to 10.71 s, and github_302 10.61 to 10.88 s.
32_floppy timed out in that comparison and establishes no final-solve win.
The final recorded Vereda and imported samples had no failures.

Decision: do not merge the general disjunction-hull prototype. Most ECA
finite-constant alternatives are already covered by #672, and this broader
analysis did not add solved tasks. The closure rationale and full comparison
are recorded in [PR #674](https://github.com/mikhailramalho/vereda/pull/674).
Boolean connective decisions remain tracked by #653; relational bounds by
#368. Neither requires preserving this prototype as a dependency.

## #596: facts, exclusions and joined guards

The full investigation is already retained in
[Comparisons the path decides](2026-11-30-decided-branch-comparisons.md).
Its production fixes landed through #672: a larger bounded literal walk,
small choice guards implied by bounds, exclusion-preserving intersections,
finite constant alternatives, and singleton recovery from Boolean exclusions
beside a small numeric interval. The old investigation branch is a snapshot
of that work, not an additional pending feature.

The detailed logger also tried applying Encoder::assuming to every delayed
branch condition. Its small reproducer folded, but this was not retained
in production because of measured costs on small tasks. The existing
path_facts_late_branch KNOWNBUG records that limitation. The local diagnostic
worktree mixes this experiment with extra fact logging, guard relearning,
query dumps and the already-retained fact fixes; it is not a tested patch
to apply wholesale.

On 32 instrumented tasks with 15 s CPU each, the final comparison against
cf4f4ab1 reduced observed plain equality side-dead cases from 1,527 to 132,
negated plain equalities from 956 to 30, and all side-dead patterns from
5,477 to 1,598. These counts depend on progress under a timeout and logging
queries, and are not speedups. The final six-task probe still saw 3,201
bit-mask equalities and 1,391 multiply/choice equalities. No sampled direct
case filled the eight-entry exclusion cap: increasing that cap was not
supported by these results.

Learning large choice guards was also tried and restricted. On identical
32_floppy IR, broad inference changed CPU from 86.33 to 97.47 s and memory
from 1,327 to 1,729 MB. Limiting inferred guards to four DAG nodes avoided
that formula expansion; a repeated restricted comparison gave 80.32 to
67.21 s CPU, with memory still increasing from 1,332 to 1,456 MB.
The retained survey records that trade-off and the historical validation.
Remaining correlations across joins belong to #368 and #653, rather than
an uncommitted diagnostic implementation.

## #598: periodic path-feasibility probes

The original PR #634 prototype queried each arrival guard after 16 path
conditions, before merging it into the next block. On eight small tasks,
aggregate walk time was 0.820 to 0.659 s, solve time 0.329 to 0.123 s,
and symbols 3,464 to 2,200. Oracle replay reduced walk time to 0.190 s,
but required an expensive recording run. A 64-condition interval was worse
than base on this sample: 0.971 s walking and 0.365 s solving.

The diagnostic path-only mode replayed only decisions where both branch
sides were infeasible, and suppressed safe-check pruning. That separates
whole-path opportunities from the oracle's other effects; it does not
provide a practical way to obtain oracle answers cheaply.

The wider comparison in the
[PR #634 closure](https://github.com/mikhailramalho/vereda/pull/634)
used base cf4f4ab1, incremental BMC, 56 tasks, three runs and a 60 s CPU
limit. Main solved 49 tasks on every run; periodic queries solved 42.
Seven tasks main solved timed out in the prototype. Examples of other
slowdowns were simple_search_value-2, 2.7 to 15 s, and list_and_tree_cnstr-1,
12 to 43 s. divbin improved from 10.6 to 2.8 s.

On the 15 most affected tasks, adaptive backoff solved 11 on every run,
a query-time cap solved 13, and both together solved 13, against base's 15.
Even allowing almost no queries left test_mutex_unbounded-2 about 20 s
slower. Counting only the query's runtime therefore misses its effect on
later solver work.

The later investigation on main 6050a9b8 is already retained in
[Asking the solver whether a path is still feasible](2026-12-01-infeasible-path-probe.md).
On its 60-task sample, both versions solved 28 tasks; total time was
438.4 to 443.6 s. It identified the loss of Bitwuzla's non-incremental
preprocessing after walk-time queries. Renewing before the final solve did
not establish a win. The later decision supersedes the earlier small-sample
optimism: do not ship periodic probes or tune the interval further on this
evidence. #598 is closed as not planned.

## #651 and the remaining temporary baseline

The diagnostic logger classified 1,326 opaque V occurrences across 40
tasks: 1,026 fp.eq, 279 fp.lt, 18 fp.geq and three fp.gt. All sampled opaque
predicates were native floating comparisons, not evidence of a general
Boolean-symbol asymmetry. The queries consumed 61.0 solver seconds; 486
self-equalities and 227 strict self-comparisons accounted for 42% of that
time. NaN semantics prevented unconditional self-equality folding.

This diagnosis, its methods and reproductions are already retained in
[What the Boolean leaf pattern means](2026-12-01-boolean-leaf-facts.md),
merged as #657. Its separate fixes landed as #659 (IEEE self comparisons),
#660 (common floating facts across alternatives), and #662 (bounded floating
choice comparisons). The uncommitted logger and classification outputs add
no separate production change or new validation claim.

The #578 temporary baseline only merged the pre-landing #669 array-read
fold into then-current main. It was used to isolate the selective-flush
measurements, which are already retained in
[Selective flushing after read folding](2026-12-01-selective-flush-after-read-fold.md)
and [Selective known-byte flushing](2026-12-01-selective-known-byte-flushing.md).
It has no independent result that needs a source branch.

## Validation and remaining work

For this documentation-only archival change, source links, referenced
commits and recorded measurements were checked against the branches, existing
surveys and PR records. No builds, new benchmark runs or regression suites
were run. Earlier measurements above remain tied to their stated revisions;
they do not predict performance on current main.

Follow-up issues: #368, #653. Both already track the remaining general
relations and Boolean connective work. The other issues discussed here are
closed; retiring their diagnostic worktrees does not claim those broader
gaps are solved.
