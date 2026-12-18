# Sequential memory before thread publication

The original unconditional forwarding described below was unsound for byval
copies and ledger-only provenance tags. Its proof claims are superseded by
[concrete agreement marks](2026-12-17-thread-prefix-agreement.md), which
require a constant object id with no unrecorded writes. The measurements
below are historical results of the earlier implementation.

Part of #2117. The five timeouts do not have one common missing loop
summary. The three race-reach programs create 10,000 workers, and two
also iterate over ten mutex-protected cache entries in each worker.
Their shared, nondeterministic critical sections cannot use the existing
array summaries: replacing the loop by its final memory would omit
observable intermediate states. A worker-count reduction requires a new
soundness argument, including joins, multiplicity and thread-local choices.

The two arraycollapse programs instead suffer from symbolic pointer reads
during initialization before the first spawn. The encoder previously
created fresh read bytes even though no foreign write could intervene.
Later field addresses then depended on those bytes throughout collection.

The walker now maintains ordinary byte memory as an exact shadow until
it encounters a spawn. Shared stores update both the shadow and the event
ledger; shared reads use shadow bytes while retaining their read events.
All clocks, guards, publication, initialization and lifetime obligations
remain in the SC encoding. The first RMW disables forwarding because its
update currently lives only in the event ledger. This is a structural
condition, with no resource-dependent switch or scheduling restriction.

Runtime argv/envp initialization must precede the SC initial-state snapshot.
The existing assume_range_dead_unsupported regression caught a contradiction
between shadow bytes and the earlier snapshot. Capturing initial memory
after mainArguments makes both representations agree.

The indirect stack-barrier case also needs finite synchronization-domain
resolution after SC reads have been constrained. Marking the nested stack
allocation alone moves its rejection to the unresolved worker mutex pointer;
it does not admit the program. That experiment was removed. Empty compiler
barriers are left to #2137.

## Validation

Measurements use the BenchExec incremental BMC and k-induction options,
ILP32, each task's selected property and a 60 second wall limit. Local
runs use an 8 GiB address-space cap; they are timing guides rather than
BenchExec resource-isolated scores. Two focused C regressions cover safe
and failing symbolic heap-prefix reads
in both data models. Native ASan/UBSan replay uses the test suite's ordered
child schedule, with LeakSanitizer disabled because the execution environment
cannot support its tracing requirements.

| Task | Property | Main (s) | Change (s) | Main result | Change result |
| --- | --- | ---: | ---: | --- | --- |
| 05-lval_ls_13-idxunknown_lock | no-data-race | 0.73 | 0.69 | FALSE_DATARACE | FALSE_DATARACE |
| 06-symbeq_03-funloop_simple | no-data-race | 3.43 | 2.29 | FALSE_DATARACE | FALSE_DATARACE |
| 06-symbeq_05-funloop_hard2 | valid-memsafety | 3.50 | 2.48 | TRUE | TRUE |
| 09-regions_11-arraylist_nr-deref | valid-memsafety | 32.93 | 5.94 | FALSE_DEREF | FALSE_DEREF |
| 09-regions_12-arraycollapse_rc | valid-memsafety | 60.15 | 60.03 | Timeout | Timeout |
| 09-regions_13-arraycollapse_nr | valid-memsafety | 60.10 | 60.02 | Timeout | Timeout |
| 28-race_reach_70-funloop_racefree | unreach-call | 60.19 | 60.83 | Timeout | Timeout |
| 28-race_reach_72-funloop_hard_racing | unreach-call | 60.09 | 60.46 | Timeout | Timeout |
| 28-race_reach_76-tricky_address3_racefree | unreach-call | 60.03 | 60.02 | Timeout | Timeout |
| bounded_spsc | no-data-race | 2.48 | 1.89 | UNKNOWN | UNKNOWN |
| clhlock | no-data-race | 2.98 | 1.83 | UNKNOWN | UNKNOWN |
| one_time_barrier_twice_2t | unreach-call | 1.60 | 0.83 | UNKNOWN | UNKNOWN |

Four previous verdicts are preserved. The table is the final batch, with
three concurrent verifier processes. Earlier runs of the prefix mechanism
reached FALSE_MEMTRACK for arraycollapse_rc in 29.40 s and 58.21 s; another
run reached UNKNOWN for arraycollapse_nr in 50.05 s with `threaded memtrack
requires suspended roots`. These gains are load-sensitive: neither fits
the final batch's limit. The three race-reach tasks still time out while
constructing bound seven; the other two retain compiler-barrier rejections,
and the pthread-divine task retains its indirect stack mutex rejection.


With one verifier process at a time, the final binary gives:

| Task | Main at 60 s | Change at 60 s |
| --- | --- | --- |
| 09-regions_12-arraycollapse_rc | Timeout (60.04 s) | FALSE_MEMTRACK (26.10 s) |
| 09-regions_13-arraycollapse_nr | Timeout (60.04 s) | UNKNOWN (suspended roots) (39.24 s) |

This isolated comparison confirms a new expected verdict for arraycollapse_rc;
the 12-task concurrent batch remains load-sensitive.

The final focused CTest set passed all 29 checks, including the existing
runtime-argument regression. The full SC native ASan/UBSan aggregate passed
when rerun alone. Both CTest halves exhausted their 295-second
limits, completing 1,799/3,973 and 1,397/3,972 tests. Initial controller
address-space limits also affected sanitizer witness replays; verifier-only
limits cleared those failures on focused rechecks. The full inventory has
not been verified.

Follow-up issues: none (the 10,000-worker timeouts stay in #2117)
