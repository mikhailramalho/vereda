Flat loop headers now receive equality candidates from constant per-path integer-phi deltas. Widths
have separate matrices. Inner loops, missing preheaders and unsupported or nonconstant deltas
exclude the loop.

Fraction-free elimination uses growing APInt widths and gcd reduction. Integer kernel vectors give
exact wrapping equalities. Constant entries move right, and repeated entry values cancel. The limits
are four candidates per header and coefficients of magnitude at most eight. Existing entry and
preservation checks still validate every candidate.

The common 216-test kinduction subset took 21.21 seconds before and 20.96 seconds after. Proposals
remain eager because there was no measured increase. No verifier timing threshold or path budget was
added.

Measurements used /home/mgadelha/tools/sv-benchmarks/c, unreach-call, --property-file --k-induction,
the YAML data model, LLVM 23 clang, CPUs 70-79, gnutimeout -s KILL 300, and four verifier processes
maximum. Totals sum task wall seconds, including timeouts.

Copied binaries use identical model bitcode and compiler-path metadata. After correcting copied
assets, all non-timeout baseline cases were rerun. An IR audit found model references only in
discover_list. The earlier SIGTERM case timed out on rerun. Raw and corrected records remain in
scratch.

Counts below are TRUE/FALSE/timeout. Neither run returned UNKNOWN.

loops-crafted-1: 18/4/33 to 23/4/28; 10034.686 to 9334.559 seconds.
loop-lit: 24/0/8 to 24/0/8; 2405.408 to 2405.476 seconds.
loop-new: 8/0/3 to 8/0/3; 1277.395 to 1288.330 seconds.
loop-invgen: 15/1/13 to 16/1/12; 3915.995 to 3617.165 seconds.

Totals changed from 65/5/57 to 71/5/51. Wall time fell from 17633.484 to 16645.531 seconds, or
5.60%. No expected-false task returned TRUE. The ten expected-false tasks gave five FALSE results
and five timeouts in both runs.

sumt2 through sumt6 changed from timeout to TRUE in 0.356, 3.433, 51.410, 88.271 and 132.968
seconds. fragtest_simple changed from timeout to TRUE in 0.171 seconds.

sumt7 through sumt9 remained TRUE but slowed from 37.897/34.938/58.810 to 113.723/293.059/248.329
seconds. bhmr2007 still timed out in the first inductive step with a + b == 3*i proposed.

The vereda suite passed 3474 tests and skipped 5, with zero failures, in 471.21 seconds. The skips
match the preliminary run. The kinduction subset passed 201 and skipped 27, with zero failures, in
24.95 seconds. All 12 new regression runs passed across 32-bit and 64-bit configurations; none
skipped.

The six C examples cover counter sums, coefficient three, negative deltas and nonzero entries.
Assertions are after loop exit. False cases add a third faulty path. Baseline returned UNKNOWN for
all three safe examples at the same three-step bound. All six native ASan/UBSan checks passed, with
leak detection disabled for the sandbox. An independent check tested kernel vectors against 5000
integer matrices.

half still timed out. Its two deltas span both counter dimensions, so there is no nonzero equality
kernel. The bounded form 2*n - i in {0,1} needs another producer. Inner loops, variable deltas and
unsupported casts were not generalized.

Follow-up issues: #1211 (sumt7 to sumt9 slower, bhmr2007 and half still time out).
