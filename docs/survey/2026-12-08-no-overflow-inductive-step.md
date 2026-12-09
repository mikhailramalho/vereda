The inductive step now accepts Property::NoOverflow as well as All and
UnreachCall. The walker already selects sanitizer overflow checks for this
property. It assumes their absence in the hypothesis iterations and checks
them in the next iteration. Unwinding and recursion obligations remain
checks in every iteration. Candidate generation, validation and dropping
are unchanged.

The property-file front end supplies signed-overflow and shift checks.
Its incremental bounds and witness defaults need no change. Correctness
witnesses remain restricted to unreach-call; no-overflow needs #1088.
A defined reach_error is an ordinary call under no-overflow in Vereda and
ESBMC. Their bodyless error sentinel ends the path. The new false regression
uses a returning definition, so its call cannot hide the later overflow.

The safe regression alternates a counter's sign. A successful negation
cannot produce INT_MIN. It needs induction to prove the unbounded loop.
The other regressions overflow on the fifth increment, with and without a
reachable reach_error. All three run at both pointer widths. Each example
also ran natively with signed-integer-overflow and address,undefined
sanitizers. A deterministic nondet stub took 250 iterations. The safe
example completed; both false examples reported only the intended overflow.

Measurements use baseline 101b64e19b1b and SV-Benchmarks 7512b3bc7703.
Python random seed 1186 selected 150 of 9318 no-overflow tasks: 83 expected
true and 67 expected false. Each run uses its task's data model and C
standard, --property-file and --k-induction, and gnutimeout -s KILL 300.
At most four verifier processes run on CPUs 0-19. Elapsed times include
compilation. Both binaries have identical library model files beside them.
Scripts, the manifest, per-task output and results are under scratch/.

Baseline returned 63 TRUE, 61 FALSE, 14 UNKNOWN and 12 timeouts. The change
returned 66 TRUE, 60 FALSE, 14 UNKNOWN and 10 timeouts. Induction supplied
0 and 4 TRUE results respectively. Neither run gave a wrong verdict.
Summed elapsed times were 4046.06 and 3497.84 seconds. The 123 tasks both
answered correctly took 439.17 and 494.77 seconds. These are single runs.
Three timeouts became induction proofs: loop-invgen/id_build in 0.192 s,
termination-crafted/Lobnya-Boolean-Reordered-2 in 0.141 s and
termination-restricted-15/b.11 in 0.165 s. Each baseline timed out at 300 s.
nla-digbench-scaling/sqrt1-ll_valuebound50 also used induction, in 1.340 s.
The expected-false nla-digbench/ps2 regressed from FALSE in 4.36 s to a
300 s timeout. Inconclusive step solves delayed the base case. No budgets
or scheduling heuristics were added. The sample's expected-false
loop-zilu/benchmark28_linear, with a reachable reach_error, stayed FALSE.

The systemc/pc_sfifo_3 ILP32 task timed out at 300 s with both binaries.
The baseline entered bound 63. The changed binary attempts induction, but
the step rejects its inner loop because it needs a constant bound.

The fresh Ninja build succeeded. The Vereda suite passed 3468 tests and
skipped 5. The k-induction selection passed 195 and skipped 27. Neither
had failures. All 6 new regression runs, 6 native sanitizer runs and 7
paired controls passed. The safe control stayed UNKNOWN without the step.

Follow-up issues: #1088 covers no-overflow witnesses; #1196 covers inconclusive steps
delaying the base case (ps2). pc_sfifo_3 needs the nonconstant inner loop of #1157.
