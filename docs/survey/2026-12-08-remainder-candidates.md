The baseline is 086899d8 on kind/1203, the head of #1205.
Candidate now has an optional constant unsigned modulus on its wrapping linear sum.
The walker validates the modulus width and rejects zero. It applies urem before testing the allowed range.
Entry and preservation obligations check every new claim. No wrapping exactness assumption is made.

The lazy recurrence pass follows constant adds and subtracts through phi and select merges.
It also follows constants merged before an increment. Zero deltas participate in the gcd.
The gcd and each observed loop modulus dividing every delta supply proposals.
Constant entries supply their unsigned residue. Other entries use a wrapping difference from the entry value.
Signed source values use their unsigned bits. Checks reject residues lost across zero or wrapping.

The final full Vereda command ran 3485 tests in 196.95 s, with 4 helper timeouts and 5 skipped.
The 4 helpers passed isolated replay in 27.55 s. The aggregate is 3480 passed and 5 skipped.
The same 224-test k-induction subset has 197 passed and 27 skipped before and 197 passed and 27 skipped after.
The subset took 6.73 s before and 6.73 s after.
The comparison selects the saved baseline or head verifier through the same four-slot launcher. Compiled C++ unit tests use the worktree build.
The 5 new programs pass all 10 verifier runs, covering 32-bit and 64-bit inputs.
The 3 safe programs prove at bound 1. Both false programs return FAILED.
The wrap test asserts after loop exit and requires the invalid mod-3 candidate to be dropped.
All 5 native ASan/UBSan runs have no diagnostics: 3 safe exits are 0 and 2 assertion-stub exits are 77.
Native runs use -fsanitize=address,undefined and ASAN_OPTIONS=detect_leaks=0.
The initial copied-binary subset run lacked adjacent library models and is excluded. The corrected copy includes them.

The 127 benchmark inputs, widths and expectations match the current sv-benchmarks YAML files.
Both sweeps use unreach-call, --property-file, --k-induction and gnutimeout -s KILL 300.
At most 4 verifiers run on CPUs 20-39. Measurement phases do not overlap other verifier runs.
Times below sum task wall times, including compilation.
mono-crafted_7 first ended with SIGTERM after 273.84 s. Its isolated baseline replay times out at 300.01 s and replaces that interrupted run.
The interrupted log and JSON are retained with the .interrupted suffix.
55 loops-crafted-1 tasks gave 18 TRUE, 4 FALSE, 33 TIMEOUT before and 21 TRUE, 4 FALSE, 30 TIMEOUT after.
Their summed wall time was 10034.38 s before and 9136.54 s after.
11 loop-new tasks gave 8 TRUE, 0 FALSE, 3 TIMEOUT before and 8 TRUE, 0 FALSE, 3 TIMEOUT after.
Their summed wall time was 1271.46 s before and 1285.04 s after.
32 loop-lit tasks gave 24 TRUE, 0 FALSE, 8 TIMEOUT before and 24 TRUE, 0 FALSE, 8 TIMEOUT after.
Their summed wall time was 2405.65 s before and 2405.62 s after.
29 loop-invgen tasks gave 15 TRUE, 1 FALSE, 13 TIMEOUT before and 15 TRUE, 1 FALSE, 13 TIMEOUT after.
Their summed wall time was 3916.33 s before and 3916.39 s after.
All 127 tasks gave 65 TRUE, 5 FALSE, 57 TIMEOUT before and 68 TRUE, 5 FALSE, 54 TIMEOUT after.
Their summed wall time was 17627.82 s before and 16743.59 s after.

Verdict changes: loopv1 from TIMEOUT to TRUE; loopv3 from TIMEOUT to TRUE; mono-crafted_12 from TIMEOUT to TRUE.
No expected-false benchmark task returned TRUE.
vnew2 proposes three mod-3 claims but still times out while solving the refined step.
iftelse rejects the mod-3 claim for j. With n=7, i=6 and j=UINT_MAX, the next state has i=9 and j=2.
A bound preventing that wrap is not inferred. Division solving and new counter-bound inference were not changed.
Deltas hidden by casts, variable updates and correlations between independent merges are not inferred.
Non-power-of-two global remainders remain outside this producer.
Commands, task logs and JSON results are under scratch/before/ and scratch/after/. scratch/measurements.md compares the runs.
Final CTest logs, native results and the regression soundness audit are under scratch/.

Follow-up issues: #1212 (vnew2, iftelse and remainders for globals).
