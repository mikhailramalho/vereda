# Termination assumptions with retained memory operations

Part of #964. The existing optimized proof copy requires total integer SSA.
That excludes fixed memory accesses even when a trusted source assumption
already gives SCEV a sufficient loop bound.

Try a fresh SCEV prover on the weakened copy before that fallback, without
optimization passes. Retain memory operations, origin checks and callback
restrictions. Normalize unseen code to unbounded before accepting a result.
The old optimized integer route and original-IR fallback remain available.

For exact i32 verifier assumptions, normalize ((V & 1) ^ 1) != 0 to
(V & 1) == 0. Both constants must be one; V remains opaque. This algebra
adds no trust in optimizer-created assumptions. Termination's existing
no-UB policy is unchanged; no other property uses this proof copy.

| Full CLI controls | Result |
| --- | --- |
| Fixed cell with assume/early return, 32/64 | 4 UNKNOWN to TRUE |
| Odd cycles, mutable bound and Boolean near misses | UNKNOWN retained |
| Original #956 null-store cases | UNKNOWN retained |
| Unusual/body-defined assume calls and existing integer gains | TRUE retained |

All 76 focused CLI comparisons and the commuted-pattern unit checks pass.
LP64 UBSan runs of the positive fixture pass for even inputs 0 through 100.
The own suite passes 2264 with four existing skips; active loop imports pass
77 with two skips. Local runs are correctness audits, not speed measurements.

| Canonical termination audit | Base | Candidate |
| --- | --- | --- |
| Historical 118 sample | 35 TRUE, 83 UNKNOWN | Identical |
| Full 2634: 1604 expected true | 946 TRUE, 658 UNKNOWN | Identical |
| Full 2634: 1030 expected false | 1023 UNKNOWN, 7 CPU caps | Identical |

Compile each full-audit task once, then use identical raw IR for both binaries
at unwind 1, with 15 CPU seconds, 25 wall seconds and 4 GiB per verifier.
Capped endpoints remain unproved. Existing time/peak records for 2627 completed
pairs cross no repository regression margin; this is not a speed claim.
All 5342 YAML, source, sibling-header and
property dependencies match pin 55691fce and current canonical 033f2a20.
There is no corpus answer gain. Follow-up issues: #964, #965.
