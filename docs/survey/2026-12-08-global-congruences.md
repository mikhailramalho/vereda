Congruences reuse the affine candidate form. In w-bit arithmetic, (x-a)*2^(w-k) == 0 is exactly divisibility of x-a by 2^k.
A power-of-two stride supplies its modulus. Other even strides supply modulus 2. This remains exact across wrapping.
Scalar globals use their header memory values. Direct stores and direct callees supply constant additive steps; constant SCEV trip counts account for bounded callee loops.
Multiple syntactic stores to a cell and recursion reject a global summary. Starts come from integer initializers or dominating scalar stores.
Additional forms are generated once after an inconclusive step. Retained steps are rebuilt so entry and induction checks validate the added claims.

The same 216 k-induction tests took 17.67 s before and 17.52 s after (-0.85%). Both runs had 189 passed and 27 skipped.
The full 224-test k-induction subset had 197 passed and 27 skipped in 18.47 s.
The full vereda suite ran 3475 tests in 461.52 s. Its progress_flush timeout came from the timeout launcher's separate process group.
A rerun with --foreground passed in 1.44 s. The aggregate is 3470 passed and 5 skipped.
The new regression comparison changed 3 safe cases from UNKNOWN to TRUE. All 4 false cases stayed FALSE.
All 8 programs passed native ASan/UBSan runs: 4 safe exits were 0 and 4 error-stub exits were 77, with no sanitizer diagnostics. Leak scans were disabled because the environment uses ptrace.

The 4 directory sweeps use unreach-call only. The 13 listed tasks retain their named properties; 8 overlap the directory sweeps, giving 132 unique task/property pairs.
Every task uses its YAML data model, --property-file, --k-induction and gnutimeout -s KILL 300. At most 4 verifiers run on CPUs 20-39.
Task times include compilation and verification. The following times sum task wall times, rather than controller elapsed time.
The 29 loop-invgen tasks gave 15 TRUE, 1 FALSE, 13 TIMEOUT before and 15 TRUE, 1 FALSE, 13 TIMEOUT after.
Their summed wall time was 3916.17 s before and 3916.33 s after.
The 32 loop-lit tasks gave 24 TRUE, 8 TIMEOUT before and 24 TRUE, 8 TIMEOUT after.
Their summed wall time was 2405.64 s before and 2405.64 s after.
The 11 loop-new tasks gave 8 TRUE, 3 TIMEOUT before and 8 TRUE, 3 TIMEOUT after.
Their summed wall time was 1273.62 s before and 1263.65 s after.
The 55 loops-crafted-1 tasks gave 18 TRUE, 4 FALSE, 33 TIMEOUT before and 18 TRUE, 4 FALSE, 33 TIMEOUT after.
Their summed wall time was 10033.56 s before and 10033.81 s after.
All 132 pairs gave 67 TRUE, 5 FALSE, 60 TIMEOUT before and 67 TRUE, 5 FALSE, 60 TIMEOUT after. Summed wall time was 18529.29 s before and 18519.73 s after.
The 13 listed tasks gave 2 TRUE, 2 FALSE, 9 TIMEOUT before, with summed wall time 2700.61 s.
The 13 listed tasks gave 2 TRUE, 2 FALSE, 9 TIMEOUT after, with summed wall time 2700.64 s.

No expected-false task returned TRUE. The older numbers in scratch/13-tasks.md are not this branch's baseline.
Aborted all-property sweeps and the mismatched-property diagnostic are excluded. The latter checked reach_error against tests declaring __VERIFIER_error assertions; matching test flags gave FAILED.
Individual commands, outputs and times are under scratch/before/ and scratch/after/. scratch/measurements.md includes the 13-task table and verdict changes.
Aliases, partial stores, variable-trip callees and caller-specific initial global values remain outside this inference. The existing loop-shape audit is unchanged.

Follow-up issues: #1203 (moduli other than powers of two, which the timed-out
vnew2, loopv1, loopv3 and iftelse need), #1204 (global recurrences through aliases,
partial stores, variable callee loops and caller-specific initial values).
