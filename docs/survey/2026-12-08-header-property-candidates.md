# Header property candidates

This records a change that was measured and not adopted: it gains no witness
in either cohort. Its code is not in the tree.

The change made the analysis stage propose integer assertion predicates at loop headers.
It also proposes the negation of branch conditions leading to error calls.
Affine expressions use header phis and values dominating the loop. Body loads
and body merge phis are omitted. Arithmetic is translated as wrapping sums.
Ordered comparisons require a constant operand. Equality can compare sums.
The existing entry and post-assumption step checks still decide acceptance.
The witness exporter and its base-header reachability check are unchanged.

The first measurement added affine comparisons alone. It gained 0 witnesses.
The second added equality and disequality of low bits, including unsigned
power-of-two remainders. Multiplication by a power of two moves the low bits
to the high bits of the existing wrapping-sum candidate. It gained 0 witnesses.
Both forms produce checked, ESBMC-validated witnesses in new fixtures.

The cohort uses the same 101 first RUNs as the checked-loop and naming studies.
Baseline, affine-only and residue runs each give 36 induction TRUE, 1 other
TRUE, 31 FALSE, 32 UNKNOWN and 1 dump-only completion. No verdict changes.
Each run gives 12 non-empty witnesses among the 36 induction proofs.
ESBMC confirms 11; the bounded-callee witness remains UNKNOWN.
The same first 20 stored SV induction TRUE tasks each give 5 non-empty
witnesses, all 5 confirmed by ESBMC, in all three measurements.
Witness attempts add --property unreach-call to the original task flags.

Subset verifier times sum to 4.945 s before, 4.893 s for affine comparisons,
and 5.069 s with residues. Medians are 0.021 s, 0.022 s and 0.022 s.
These are single sweeps of the original flags, using reported total time.
Front-end wall sums are 17.086 s, 16.998 s and 17.290 s respectively.
Runs use CPUs 70-79, four workers, external 60 s kill timeouts and 7 GiB.
ESBMC 8.8.0 validates with --validate-correctness-witness and k-induction
through bound 10. Scripts, task lists, YAML and logs are under scratch/.

LLVM has removed state used only by several properties before this analysis.
For example, kinduction_scalar_safe has no integer header phi and its
assertion argument is constant 1 in the prepared IR. More candidates cannot
recover that source value here. Lock tasks also reset body state before checks.
Base-case intervals were not added. The retained base walk exports header
guards, but not header values or per-bound ranges. Capturing these and
querying ranges would add walker and solver work beyond this producer.
No source reconstruction, memory predicates or recurrence changes were added.

The six new C fixtures cover two accepted forms, two entry-refuted forms
and two reachable violations, each in both data models. All 12 runs pass.
ESBMC validates all 4 positive witnesses. Native executions of all 6 examples
pass address and undefined-behaviour sanitizers, including violation paths.
Leak detection is disabled because of the sandbox ptrace restriction.
One existing test now excludes dropping its particular interval rather than
excluding all dropped candidates; the new producer can propose extra claims.

The full suite covers 3500 passes and 5 skips after 13 reruns. Eleven reruns
fix the slot wrapper's missing Rust compiler path; two check the narrowed
interval expectation. The k-induction run has 201 passes and 27 skips.

Follow-up issues: #1181 (source state removed before candidate discovery, memory
predicates for body-reset state, base-case header ranges).
