# Sequential induction through callees (#1194)

Sequential induction now collects outer headers through direct calls outside
loops. The call audit requires every function containing a sequential loop
to have one call path from entry. Recursion, nesting in sequential mode,
and calls to these functions from loops remain refused. The existing
single-loop and bounded-inner-loop modes retain their call audits.

Defined callees are visited in call order. Each step uses the real call
chain, arguments, local bindings and frame. One call path ties each header
to one activation, so the existing sequential obligations compose through calls.
Earlier loops use their existing transitions, including loops in earlier
calls. Checked exits return through the callers. Later loops end paths.
The driver's shared candidate removal and per-header steps are unchanged.

Four C regressions run at 32 and 64 bits. Two callee loops prove safe at
bound 1. Violations in the second loop and after the last return remain
FAILED. A function with two loops called twice remains refused.
All four run natively at 64 bits with ASan and UBSan, with choices returning 1
and leak detection disabled for the sandbox. Both false cases reach their
intended assertions. There are no sanitizer reports.
The formula test compares resumed and fresh steps at bounds 1, 2, 4 and 7
with one loop in a callee and another in its caller, for safe and false code.

The Vereda suite has 3470 passes and 5 skips in 378.31 seconds.
The k-induction subset has 197 passes and 27 skips in 16.52 seconds.
CTest used -j16 with four processor slots per test. A launcher limits actual
verifier processes to four, including internal test workers, and uses
gnutimeout --foreground -s KILL 300 to preserve test process groups.

The benchmark sample uses seed 1194 and the 1079 records classified as
not exactly one outer loop in scratch/1134-classified.json. It contains
75 expected TRUE and 75 expected FALSE tasks. Each half has 25 neural-network,
25 combination, 15 cir2c-esbmc and 10 other tasks. Runs use the YAML property
file and data model, --k-induction, and gnutimeout -s KILL 300 on CPUs 50-59,
with four verifier processes. Each task's wall time includes compilation.
Preliminary partial sweeps were discarded. The final before and after runs
are separate, without builds or tests alongside them.

All 150 per-task verdicts are unchanged: 18 TRUE, 49 FALSE and 83 timeouts,
with no UNKNOWN or error results. No verdict disagrees with its expected
result. All TRUE results come from complete base cases; new steps give 0 TRUE.
Summed task wall time is 26828.1 seconds before and 26891.7 seconds after.
Sweep wall time is 6827.8 seconds before and 6843.9 seconds after.
Median task wall time is 300.0 seconds in both runs, including timeouts.

After the change, 31 tasks reach step solving: 15 expected TRUE and 16 FALSE.
The other 119 report unsupported steps: 97 for loop shape or activation,
12 for allocation, 7 for external calls and 3 for lifetime-changing intrinsics.
Loop write-set and invariant policies are unchanged.
Per-task logs and records are in scratch/before/ and scratch/after/;
scratch/sample.json and scratch/measurements.json hold the sample and aggregates.

Follow-up issues: #1207 (multiple call paths, nested sequential loops, recursion).
