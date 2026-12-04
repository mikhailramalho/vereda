# Identifying loops that keep raising the bound

Issue #816 asks which function owns the loop in a repeated "Bound k too
small" diagnostic. The ESBMC comment names only a function-local loop
number. The private implementation at d4a30f96cf6adad2ea5ca422e56a8a8ba7ea3e1d,
based on main ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4, adds the property ID,
file, line, column and function without changing that comment or witnesses.
This candidate is rejected because its repeated diagnostics cost too much.
The remaining work stays tracked by #816.

Current unwinding properties use assertion IDs, rather than the older
unwind IDs in the issue example. The final results table numbers them only
after incremental progress returns. Sorting and numbering every check at
every bound added 11-15% CPU time in tiny-bound runs. The revised candidate
instead computes the selected check's stable source-order rank without
mutating any check, and streams its location without temporary strings.
Tests cover two functions whose first loops are both loop 0, a preceding
assertion, missing debug information, tied locations and comments, source
order differing from walk order, and separate function and property counts.

Both binaries use RelWithDebInfo, LLVM 23.1.6 and camada 0.27. All builds,
tests and measurements ran locally. The full vereda suite completed 1,518
selected tests without failures, with one existing skip. A stride-seven
imported sample completed 934 tests without failures, with 490 skips. Both
new source regressions
failed on main only because the diagnostic metadata was absent.

The 18 performance guardrails used same-core sequential pairs, alternating
order, on physical cores 35-39, with a 200-second wall cap and 6 GB address
space limit. The first 17 inputs are from SV-Benchmarks f3feef51, using their
YAML data models and unreach-call property. The uthash_SFH_test9-2 input used
only --unlimited-k-steps and the default host width and checks. All 18 pairs
finished with matching verdicts and no errors or timeouts. Peak memory rose
at most 3.3%. Individual CPU changes ranged from -6.6% to +5.9%; the large
solver cases with differences above 5% never printed the changed diagnostic.
These single-pair differences do not establish a speedup or a regression.

The affected tiny-bound cases are decisive. With one million bounds and
output to /dev/null, unreach_branch5 used median 11.50 versus 11.65 seconds
of CPU time, a 1.3% increase. A second-core, opposite-order repeat of
longjmp_19-simpler_true with unreach-call used 19.40 versus 21.02 seconds,
an 8.4% increase across three pairs. Five default-check pairs used 22.95
versus 25.26 seconds, a 10.1% increase. At 100,000 bounds with regular-file
output, three default-check pairs used 2.55 versus 2.81 seconds, a 10.2%
increase. Each bound had only one check, so the rank helper skipped its own
entry; the remaining formatting cost still fails the performance guard.

The optional repeats of the four broad timing outliers were stopped once
the focused measurements established this stable regression. They are not
used as evidence. The implementation remains private for review and is not
recommended for publication. A cheaper diagnostic still needs to satisfy
#816 without hiding this repeated-output cost.

Follow-up issues: #816.
