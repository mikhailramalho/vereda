# Exact products in the induction step

Issue #1363 asks whether #1644 makes the product abstraction introduced for #1349 unnecessary. The trial removed the two lines in the driver that enable product abstraction when no candidate has a positive-product condition. This keeps both multiplication and its overflow predicates exact. The base case, division abstraction and step scheduling use the same code in the trial and main.

The local benchmark corpus contains 1,084 relevant YAML property entries. The local sample limit was 60. For each suite and property, the sampling script sorted entries by the SHA-256 digest of the suite-relative YAML path (including the suite directory), a space and the property stem. It took entries from the high end in round-robin order until it reached 60. The order of groups followed the first matching property in sorted YAML files within each suite, with suites in the order below.

| Suite | Available unreach-call | Sampled | Available no-overflow | Sampled |
|---|---:|---:|---:|---:|
| nla-digbench | 29 | 7 | 55 | 7 |
| nla-digbench-scaling | 424 | 6 | 465 | 6 |
| loop-invgen | 29 | 6 | 16 | 6 |
| loop-lit | 32 | 6 | 19 | 6 |
| loop-new | 11 | 6 | 4 | 4 |

Each invocation used the YAML input, property and data model, LLVM 23 clang, and `--incremental-bmc --k-induction`. Wall time includes the front end. Each invocation had a 60-second external kill limit, with at most two running concurrently on CPUs 70–79. The supplied comparison binary is from `bd20445e2`. The control and trial were built from `d7f01e9cb`, which includes #1644.

| Binary | TRUE | FALSE | TIMEOUT | Other |
|---|---:|---:|---:|---:|
| main at bd20445e | 37 | 2 | 21 | 0 |
| main at the trial's base | 41 | 2 | 17 | 0 |
| trial | 40 | 2 | 18 | 0 |

Supplied and trial both answered 37 properties. Summed wall times were 22.19 s and 25.20 s respectively.

| Task | Property | Supplied | Trial |
|---|---|---|---|
| nla-digbench/ps5-ll.yml | unreach-call | TIMEOUT | TRUE |
| nla-digbench/sqrt1-ll.yml | no-overflow | TIMEOUT | TRUE |
| nla-digbench-scaling/prod4br-ll_valuebound5.yml | unreach-call | TRUE | TIMEOUT |
| nla-digbench-scaling/cohencu-ll_unwindbound50.yml | no-overflow | TIMEOUT | TRUE |
| nla-digbench/ps6-ll.yml | unreach-call | TIMEOUT | TRUE |
| nla-digbench-scaling/sqrt1-ll_valuebound2.yml | unreach-call | TRUE | TIMEOUT |
| nla-digbench/ps6-ll.yml | no-overflow | TIMEOUT | TRUE |

Control and trial both answered 41 properties. Summed wall times were 67.73 s and 44.42 s respectively.

| Task | Property | Control | Trial |
|---|---|---|---|
| nla-digbench-scaling/prod4br-ll_valuebound5.yml | unreach-call | TRUE | TIMEOUT |
| nla-digbench/ps6-ll.yml | unreach-call | TIMEOUT | TRUE |
| nla-digbench-scaling/sqrt1-ll_valuebound2.yml | unreach-call | TRUE | TIMEOUT |

All definite answers agreed with their YAML verdicts.

The trial proved the unreach-call property of `ps6-ll` by induction at bound 1 in 17.72 s. On both lost unreach-call properties the trial was still solving the first inductive step at the deadline. Main reached complete base unwinding at bound 5 for `prod4br-ll_valuebound5` (0.52 s) and bound 3 for `sqrt1-ll_valuebound2` (0.17 s). The finite-base scheduling in #1644 applies to no-overflow. It gives neither reachability task an opportunity to progress past that first step.

The trial lost two answers and gained one against the main at the same revision. The product abstraction was restored. The four additional proofs common to the control and trial compared with main at bd20445e predate this change.

## Extending finite-base priority to reachability

The follow-up removes the property filter on #1644's finite-cut rule and removes the product abstraction. On the same 60 properties it gave 40 TRUE, 2 FALSE and 18 TIMEOUT. Every verdict matched the first trial. The 41 properties also answered by main took 48.82 s in the follow-up and 67.73 s in the checkout. All definite answers matched the YAML verdicts.

For unreach-call, `ps6-ll` deferred the nonlinear step at bound 1 and proved by induction at bound 3 (37.85 s). Both scaling tasks still timed out solving the first step. ScalarEvolution reported an unknown maximum backedge count on the prepared IR of both loops. Their cuts therefore have no certified bound for #1644 to use. Main's complete unwinding at bounds 5 and 3 establishes those bounds only after the base has reached them.

Neither trial is adopted; products stay abstract in the step.

Follow-up issues: #1196 (run the base case past a stuck step, which would cover prod4br and sqrt1, whose loops have no bound ScalarEvolution can certify) and #1363, which stays open until then.
