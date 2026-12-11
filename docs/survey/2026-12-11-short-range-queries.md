# Short range queries in trex01 (#1257)

The baseline is main at 4efb5fc4. Times come from a shared machine on 20
cores and guide, rather than settle, the comparison.

## Costs and retained changes

The main trex01 profile at bound 200 attributes 19.92% of cycles to
Encoder::known, 17.28% to Terms::node, 13.90% to shapes, 9.78% to srange and
6.58% to rangeOf, agreeing with the issue's diagnosis of short range queries.
The initial full RUN is UNKNOWN at bound 384, in 174.789 s verifier time.

Main already caches a condition's structural answer: dbbd0d8c (#795) added
literalCache, shared by equalities, narrow and truths during learn. Its answer
depends only on the immutable condition and its polarity, not on path facts.

The retained change passes an already fetched fact from srange into rangeOf,
and from narrow into both walks and its exclusion list. A pointer to nullopt
also means already looked up and absent. No facts cache survives a query or a
set callback. The operand traversal, range arithmetic and node/ite budgets are
preserved.

narrow::now handles a constant directly without invoking either range walk,
and therefore does not clear scratch for it. The old constant query's unsigned
range is its point interval, ignoring facts; its signed range meets the signed
point with the signed fact. If that intersection is empty, now leaves the full
signed bounds, exactly as before. Exclusions still come from the fact. The next
nonconstant now query clears both maps and resets both budgets.

An unrestricted constant shortcut inside srange was rejected after a new unit
case exposed a changed decision (1 became -1). A constant's scratch entry can
let a later node compute without spending another unit of the node budget.
The regression first queries a 400-add sum under signed [-3, 3], then tests the
sum plus 5: caching 5 is essential once the signed walk's budget is exhausted.
All srange callers retain the original constant caching; only narrow::now's
independent constant query is skipped. The new regression passes with this
restriction, including a conflicting-constant-fact case in narrow.

## Experiments not retained

| Trial | Measurement at bound 150 | Decision |
| --- | --- | --- |
| Guard empty scratch clears | 24.52 s user CPU versus 24.59 s main | Omit: no benefit; LLVM 23 DenseMap::clear already returns when empty |
| Cache complete now answers, invalidate on each set | First run 21.638 s wall versus 21.353 s without it; later 22.86 s CPU with it versus 21.90 s without | Omit |
| Map of known answers per node | 25.14 s CPU versus 22.86 s with direct fact passing | Omit the map; share the fact directly |
| Constant intersection inside narrow, skip its scratch clear | 20.93 s CPU versus 21.56 s for direct fact passing alone | Keep |

The first facts-map timing was contaminated by getenv in the temporary debug
instrumentation (11.61% of profile samples). The map measurement above was
repeated after making that flag check constant. No new cache is retained.

## Correctness checks

Temporary development checks recompute unsigned and signed ranges with the old
lookup/constant path, restoring starting scratch maps and budgets between the
two computations. They compare optional emptiness, endpoints and unsigned
stride. Trial now-cache hits were also recomputed and compared. These checks
passed on trex01 through bound 150 and on assume_range_branch,
assume_range_branch_fail, assume_range_loop, range_walk_budget_safe and
range_walk_budget_false (5/5), and passed again after the constant change.
All diagnostic code was removed before the clean full build.

New assertions in signed_ranges check one lookup for present and absent facts,
changed and removed facts between queries, a set changing facts between two
literals in one narrow, and a conflicting signed fact making a constant's
range empty. signed_ranges and the focused condition_literals, given_bounds
and given_open_query tests pass.

## Timing guide

The clean head and main repeats give these user CPU times. All trex01 results
remain UNKNOWN at the indicated bound, with the same checks and symbols.
Full-RUN peak memory is 465 MB on main and 468 MB on head.

| Test | Main | Head |
| --- | ---: | ---: |
| trex01 --k-induction --max-k-step 150 | 24.59 s | 13.90 s |
| trex01 --k-induction --max-k-step 200 | 46.79 s | 27.06 s |
| trex01 RUN: --k-induction, through 384 | 175.88 s | 113.48 s |
| signed_ranges unit | 12.40 s | 6.99 s |
| symbolic_remainder_ranges unit, 565,160 valuations | 0.01 s | 0.01 s |

The head figures above use the corrected narrow-only code.

These are guides on a shared machine, not thresholds. Full-RUN wall repeats
are 240.69 s main and 120.66 s head; scheduling delays make them noisier than
CPU times. The corrected code and the budget regression pass; the unrestricted
srange shortcut's earlier timings and sweep are not final validation.

## Differential validation

The baseline is main's binary at 4efb5fc4 with its own vereda.py. Each YAML supplies input files, ILP32/LP64 data model
and expected property verdict. Both versions use --incremental-bmc
--k-induction, a 30-second process-group limit and at most 20 workers, with
inherited CPU affinity. The lists contain 1,198 reachability and 8,149
no-overflow tasks.

Main finished with 443 SUCCESSFUL, 237 FAILED and 518 timeouts for reachability,
and 4,257 SUCCESSFUL, 3,520 FAILED and 372 timeouts for no-overflow. None of its
answers contradicts the metadata. The unrestricted trial was archived and excluded. The complete corrected head
finishes with 454 SUCCESSFUL, 239 FAILED and 505 timeouts for reachability,
and 4,267 SUCCESSFUL, 3,521 FAILED and 361 timeouts for no-overflow. There are
no wrong answers or answer flips, and 25 main timeouts gain answers. One batch
loss, no-overflow geo1-ll2_valuebound50 (main FAILED in 29.350 s, head timed out
at 30.005 s), is retained in the raw data. Paired reruns under the same 30 s
limit return FAILED on both: main 14.371/14.341 s, head 15.791/14.472 s, with
only 0.006–0.007 s walking on either. The loss does not reproduce; no confirmed
answer loss remains. The front ends are byte-identical and all 18,694 results
have Boolean metadata expectations. The two requested ctest halves pass: 0 failures out of 2,081 tests in 73.67 s,
and 0 failures out of 2,080 tests in 94.02 s. Five invocations are skipped
(interval_calls_contexts_safe twice, path_facts_late_branch, and
termination_pointer_phi_list_safe twice). In the sweeps, 865 task/property
pairs time out on both versions and remain unverified. Trex01 remains UNKNOWN
through bound 384.

Not done: incremental BMC still walks the earlier bounds again at each
bound, which needs a separate mechanism.
