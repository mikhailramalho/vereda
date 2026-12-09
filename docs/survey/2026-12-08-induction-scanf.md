# Constant scanf formats in the inductive step

The induction audit now admits constant scanf, fscanf and sscanf formats.
The write analysis collects scalar conversion targets and writable fixed
pointer arguments. The step havocs their complete objects and the external
state before walking an arbitrary iteration. The existing scan summary still
sets the return range and guards conversion writes on partial assignment.

String conversions do not add their destinations to the havoc plan.
Every underlying object of a %s or %[ target must already occur in the
independent loop write set. A separate scalar store can supply that coverage.
The complete object is havocked, even when the store touches only one byte.
Uncovered strings remain UNKNOWN. Pointer conversions, allocation conversions,
dynamic formats, positional formats and unparsed directives remain refused.
The existing initialization-check restriction also applies to scanf.

There are 12 new C tests, each run for 32-bit and 64-bit targets.
They cover the issue example, two scalar conversions, fscanf, sscanf,
covered strings and uncovered strings and scansets. The 5 false tests
observe a scanned value in the next iteration, after a safe first bound.
The native sanitizer runs use 4 inputs per program and 2 nondeterministic
iterations. All 48 executions passed ASan and UBSan. Each false program
reached its intended assertion violation.

The host fscanf declaration introduces a nonnull sanitizer helper that the
existing audit refuses. The fscanf regressions use the standard prototype
without that host attribute to exercise the I/O path itself.

The fresh build and final rebuild passed. The final kinduction subset had
213 passes and 27 skips across 240 registered cases, including all 24 new
32-bit and 64-bit runs. The full vereda suite ran 3491 cases in 396.04 s:
3474 passed, 5 skipped and 12 failed because of the scratch timeout wrapper.
One process-group cleanup test timed out because the wrapper created a new
process group. Eleven Rust tests could not find the saved compiler path
beside the wrapper. Preserving the process group and copying that path into
scratch fixed the harness. All 12 cases passed on rerun in 2.45 s.
The resulting full-suite coverage is 3486 passes and 5 skips.
No benchmarks or workload surveys were run. Commands used CPUs 20-39.
The CTest configuration in build assigns 4 processor slots per test so
-j16 runs at most 4 tests. A scratch wrapper applies gnutimeout -s KILL
to verifier launches. These test controls are not verifier heuristics.

Follow-up issues: #1148 (the nonnull check of glibc's fscanf),
#1149 (pointer and allocating conversions, v* forms, strings covered by
mapped roots).
