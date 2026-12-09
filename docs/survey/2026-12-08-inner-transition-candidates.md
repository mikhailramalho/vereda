# Checked candidates in inner transitions

An inner transition first runs without hypotheses. An inconclusive transition
may retry with candidates at that header. Entry is checked before havoc;
the candidates are assumed at the arbitrary header and checked on back edges.
Both obligations stay checked during assumed outer iterations. They share
one claim per candidate. Refuted candidates are dropped and the step rebuilt.
Entry and preservation establish the conjunction at every reachable header.
The checked prefixes from the inner-transition argument stay in place.
A failed abstract step still cannot supply a program counterexample.

Start/limit bounds are generated only for a selected, refined inner header.
They are cached separately from general candidates, with local rejection
history. Outer steps and preceding-loop transitions never assume these bounds.
Bounds use signed modular differences and the existing affine-range format.
Overshoot and wrapping proposals must pass entry and preservation.

Refined steps solve ordinary properties, candidates, then unwinding cuts.
A failing property makes the step inconclusive without proving unused
candidate obligations. A successful step still discharges all 3 groups.
Each step invocation selects a header once for replacement and refinement.
Other retries drop a candidate. No time, budget or termination rule was added.

Measured the 15 slowest passing runs from the original 25.13 s subset alone,
at most 4 at once on CPUs 20-39 with gnutimeout -s KILL 300.
Their summed wall times were 21.673 s baseline, 29.399 s unrestricted,
and 21.492 s fixed. Nested_counter_safe rose from 0.548 to 3.974 s and is now
0.643 s. Several_inner_safe rose from 0.527 to 3.886 s and is now 0.649 s.
Both regressions had 0 drops and 9 rounds. Abstract attempts added a candidate
obligation without adding symbols. Solve times rose from 0.316 to 3.745 s
and 0.262 to 3.615 s. Neither had new recurrence-bound proposals.
Prefix_false had 3 drops and 10 to 19 rounds, but added only 0.030 s.
The cost was mainly the grouped query, so batch candidate removal was not added.
All 15 timings, rounds and logs are recorded in scratch/performance-results.md.

The original subset took 13.88 s; unrestricted took 25.13 s; fixed took 16.16 s.
A fresh baseline with frozen scheduling data took 15.16 s. The fixed existing
tests took 15.73 s. The full fixed subset includes 6 new regression runs.
CTest -R kinduction: 245 passed, 27 skipped. CTest -L vereda: 3518 passed,
5 skipped after 4 wrapper tests passed resource-isolated reruns. Both used -j16.
A launcher limited live verifiers to 4. All 3 native ASan/UBSan runs passed
again with finite choices, intended exits and ASAN_OPTIONS=detect_leaks=0.
The safe fixture needs start/exit relations. False fixtures reject failed
preservation and retain a violation in an independent exit value.

The recursive interval tests originally banned every candidate log line.
Global bound proposals violated that expectation for their independent counter.
Their original expectations are restored now that bounds are generated lazily.
Kinduction_nested_bounded_safe still proves at k=1 rather than k=3: the checked
inner counter/value recurrence preserves its exit parity. Its expectation
requires an induction proof without fixing the old bound.

The 13 properties from the prior survey used YAML architectures, --property-file,
--k-induction, CPUs 20-39, at most 4 verifiers and gnutimeout -s KILL 300.
No verifier tests overlapped these benchmark phases. Baseline: 4 TRUE, 2 FALSE,
7 TIMEOUT, sum wall 2101.89 s. Fixed: 6 TRUE, 2 FALSE, 5 TIMEOUT, sum wall 1502.64 s.
Nested9 proves in 0.85 s; nested3-1 in 0.18 s. No false task gave TRUE.
Commands and times are in scratch/benchmark-performance-results.md.
Follow-up issues: #1179 (nested6, apache-get-tag and pc_sfifo_3 still time out).
