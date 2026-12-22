# Skip disjoint race pairs and dead trace checks

The SC walker previously visited every earlier memory access for each new
one. It repeatedly walked backwards through markers and byte events to
find the start of a potentially conflicting operation. During collection,
each access records the current event index and the ledger grows by
appending. Scan it forward once. At a thread boundary the initial start
is zero for main or the creator's clock for a worker. Within a thread,
changing clocks makes the preceding clock the start. Events that share
a clock keep the same start.

Index earlier threads' accesses by the constant 32-bit object identifier
extracted from the pointer. Keep symbolic identifiers in a separate list.
A later symbolic identifier checks every earlier thread's access. A later
constant checks its own bucket and the symbolic list, merged by access
index. This preserves the order of claims and the reported race peer.
The original guard, alias, byte overlap, lock, creation, atomicity and
interval tests still decide every possible conflict. Accesses to one
object or through symbolic pointers can still require quadratic work.

A claim whose violation term is already false cannot be the occurrence
selected for replay. Drop only its trace step. The numbered check, the
OR with later occurrences, and transition and induction bookkeeping are
unchanged. The retained trace now charges storage only for surviving
steps.

## Paired measurements

Release builds against main `50234438d`, LLVM 23.1.6, camada 0.27, CPUs
20–29. The table reports medians over three paired runs, alternating
which binary runs first. Each cell gives main / patch. Wall time and
user instructions include the front end. Peak memory is Vereda's reported
MB. Other tests ran concurrently.

| Case | Wall, s | Walk, s | Billion instructions | Peak MB | Both verdicts |
| --- | ---: | ---: | ---: | ---: | --- |
| Disjoint writes, R=32 | 2.134 / 1.630 | 0.733 / 0.228 | 6.431 / 4.058 | 180 / 180 | SUCCESSFUL |
| Shared byte, R=32 | 16.769 / 14.649 | 0.741 / 0.251 | 34.156 / 31.779 | 375 / 375 | FAILED |
| Shared byte, R=8 | 1.129 / 1.033 | 0.092 / 0.056 | 2.889 / 2.741 | 110 / 109 | FAILED |
| Safe assertions, N=200000 | 1.531 / 1.430 | 1.307 / 1.213 | 5.231 / 4.775 | 147 / 94 | SUCCESSFUL |
| Late assertion, N=10000 | 0.333 / 0.329 | 0.070 / 0.067 | 0.520 / 0.494 | 42 / 40 | FAILED |

The cases ran with `-m64`. The write tests used
`--ub-data-race-check --unwind 33`. Declare 128 global volatile unsigned
chars named v0 through v127. Start one worker and join it after the
main-thread writes. Both threads execute a loop from zero to R exclusive
with 64 direct assignments of the iteration number per iteration. The
worker writes v0 through v63. Main writes v64 through v127 for the
disjoint case or v63 through v126 for one shared byte. At R=32 that
gives 4096 writes and 4,194,304 cross-thread pairs. The index leaves
zero candidates in the disjoint case or 1024 pairs in the shared case.

The assertion loop used `--unwind 200001 --no-summarize-array-loops`.
For unsigned i from zero to N exclusive, call `__VERIFIER_assert` three
times, checking i differs from N+3, N+4 and N+5. The late failure checks
against N−1 in the third call. At N=200000 with all checks safe, the
trace omits 600000 unreachable check occurrences while retaining all
three properties.

For all three pairs on each row, the reports including counterexamples
matched byte for byte after excluding the banner, INFO and PROGRESS
lines. The same comparison passed for four smaller controls:
`data_race_order`, `data_race_volatile_steps`, `data_race_mixed_objects`
and `incremental_folded_false_claims`. The mixed case checks all four
possible alias combinations in claim order. The incremental case keeps a
successful property and two late failures across checkpoint restores.

## SV-Benchmarks controls

Four tasks selected from the December 21 nightly ran through
`vereda-wrapper.py -m32 --incremental-bmc --k-induction` with the
no-data-race property. Both binaries matched the YAML verdicts in one
pair per task. Instruction counts changed by less than 0.1% each, so
these examples give no evidence of a general speedup on the suite.

| Task | Wall, s | Both verdicts |
| --- | ---: | --- |
| goblint-regression/09-regions_04-list2_nr.c | 7.27 / 6.75 | TRUE |
| goblint-regression/09-regions_03-list2_rc.c | 6.05 / 6.15 | FALSE_DATARACE |
| pthread-race-challenges/per-thread-index-inc-race.i | 4.66 / 4.26 | FALSE_DATARACE |
| pthread-race-challenges/per-thread-array-join-counter-race.i | 18.90 / 17.17 | FALSE_DATARACE |

Follow-up issues: none
