# Keep bounded lookahead before metered folded extensions

The CI regressions had two different causes. The recursion walks contain no
loops. Nevertheless every instruction searched the complete suspended caller
stack for a loop owner. At twelve thousand recursion levels that changed a
linear walk into quadratic bookkeeping. It ran even with an explicit unwind
bound, when no folded extension could occur.

The remainder and aggregate-copy/move cases were delayed by too little base
lookahead. Their general growth allowance was only eleven or fifteen units,
derived from the configured maximum bound. Address, guard and aggregate
observations spent those units before the short base walk could finish.
The driver then attempted increasingly expensive induction steps, even though
main already found the bug or complete safety proof in its bounded prefix.
The extra wall time appears in inductive solving, not the reported base walk.
The 64-bit copies expose more symbolic address structure than their 32-bit
counterparts, which explains the disproportionate cost in those runs.

The walker now preserves main's shared bounded-lookahead allowance, with its
original reachability, check, symbol and exact-count conditions. A separate
growth allowance permits longer folded execution afterwards. Growth during the
prefix consumes that allowance too; the prefix remains available independently
when the growth allowance is exhausted. Neither allowance
is a time limit, and the bounded prefix does not impose a total iteration cap.
The explicit zero-budget setting still disables both. The bounded prefix is
shared across loops and calls; it cannot multiply with nesting. The general
phase retains the shared and local storage ceilings and exclusive loop
footprints from the preceding change. Ordinary scheduled iterations are never
aborted by a storage ceiling. Symbolic thread setup control keeps its deeper
bound, including the three-worker setup regression.

Term and memory-copy observations are lazy: ordinary base execution does not
traverse growth DAGs, decompose addresses for the meter or scan copied cells.
Only an actual extension enables them. Instruction ownership is resolved once
per block during metered work; a suspended call carries the owner's stack index
and loop identity into its callee. Loop-free recursive calls have no owner to
resolve and do not scan caller frames. Active-owner lookup reads map entries by
reference, avoiding copies of the saved phi vector and memory snapshot. A child loop still owns its instructions,
so repeated inner work cannot enlarge its parent's footprint. Logical state
observations include the effects of callees and ordinary children executed
inside an extended parent. Auxiliary induction storage checking still measures
its own transition work; its exhaustion cannot certify a program property.

Every executed transition, property check, path guard and reachable unwinding
obligation remains present. The change grants bounded work or declines further
extension; it neither assumes a loop exits nor admits a candidate. The existing
candidate-query skip remains limited to a completed base whose program and
unwinding checks have folded. Such an answer does not consume candidate evidence.

The broader suite also exposed an opaque-pointer boundary when a longer walk
completed a termination loop. A numeric oracle can designate a public global
without an explicit IR address use. The established memory model keeps such a
symbol private; its folded state is therefore insufficient evidence for a
longer extension. The new general extension declines that case and leaves the
ordinary schedule and main's bounded prefix available. This preserves the
opaque-store controls' UNKNOWN verdicts without changing ordinary address
exposure or adding alias candidates to walks that never extend. It does not
claim that symbolic pointers are disjoint from public globals.

Thirteen induction fixtures needed symbolic progress or exits to retain their
original step checks when main's prefix was restored. Their expected step and
verdict checks remain active. The memcpy and integer-range mutation controls
still require the step, rather than finding the bug during the first base.
The summary-prefix fixture retains its summary message and failing verdict;
its error now occurs at prefix index two, after the bounded lookahead, rather
than index zero. The computation and the summary's stored values are unchanged. The imported
goto-before-loop control retains a fresh exit and its capped UNKNOWN answer,
with an explicit final-step check; it now runs as CORE instead of a stale
FUTURE expectation for a differently formatted UNKNOWN line.
The two imported array-summary twins expected one summary even on current
main, which emits two; their summary counts now match both binaries. String
header, nested-header, general resume and sequential-header controls retain
their cut/resume messages. The
latter reuses an existing nondeterministic stamp for its temporary loop bound,
then constrains the original trip count at the suffix: its exact five-symbol
check is unchanged.

The broad pass found three constant-store termination cycles that main declines
at its small bound. Writes rebuilt persistent trie paths despite restoring the
same byte contents. Comparing only root pointers missed the cycle and let a
zero-retention walk run forever. Cycle comparison now uses the trie's diff to
compare changed subtrees by value. This still only declines further extensions;
it does not certify nontermination or discard a reachable path. These three
cases again return UNKNOWN promptly, including the integer-address alias.

The eight CI cases retain their verdicts and pass the actual bench regression
predicate in three repeated main/final measurements. Copy, move and remainder
answers take about 0.22–0.27 seconds. The two recursion walks take 0.196 and
0.388 seconds, versus main's 0.215 and 0.344 seconds, with essentially the same
memory footprint. The complete sixty-row sample retains forty-two TRUE answers;
twelve rows time out and six cleanup rows exhaust the address-space limit in
the solver, as they did in the preceding report. No definitive sample answer
contradicts its property expectation. Mono3_1 remains FALSE, mono-crafted_10
remains TRUE at about fifty-two MB, p33/p33b stay below sixty MB, and p36–p42
retain their expected answers. All twenty guard mutations are caught.
The all-label inventory has 15,606 completed records: 12,939 pass and 2,667
non-CORE skips, with no failures or skipped CORE case. Three interrupted
quarter-three cases were rerun within a disclosed 285-second harness limit.
The CORE incremental solver case answers FALSE on both fresh main and branch
in about 168 and 166 seconds; the two non-CORE cases time out. Individual task
times and CTest summary lines are kept with the measurement logs.

Follow-up issues: none
