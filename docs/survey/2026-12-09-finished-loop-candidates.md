# Candidates after a loop finishes (#1224)

## Reproducer and baseline

`tests/vereda/kinduction_finished_candidates_safe.c` counts x from 0 to 7
while updating an unsigned nonlinear accumulator. The accumulator prevents
an array-loop summary from hiding the example. An unbounded nondeterministic
second loop checks x == 7. The first header's candidate is x in [0,8): its
exit guard x >= 7 and that candidate together imply x == 7.

In both 32 and 64 bits, the saved unmodified `build/vereda-base`, with the
adjacent models-32.bc and models-64.bc, retires the first loop at bound 8
and returns UNKNOWN through bound 16, both with `--k-induction` and with
`--k-induction --max-inductive-step 3`. The fixed driver proves the program at
bound 8 in both modes. All runs use the unreach-call property. Bounds are
explicit so that losing the proof gives a reproducible finite UNKNOWN.

## Implementation and soundness

The base walk checks candidates on incoming arrivals at every loop header,
including the initial visit, intermediate visits, and the final visit that
takes the exit. It never assumes candidates. As with the step's entry check,
each violation is the disjunction of guarded failures before candidate
assumptions. Array summaries and iterate-rest abstractions remain enabled.
Since they skip header visits, they add a constant failed internal obligation for every
candidate of that loop. This invalidates even a partially checked prefix: no
candidate can be retained using evidence that omits summarized visits.

Internal candidate claims live in the ordinary claim table and check vector.
Their terms are merged and restored by the existing checkpoint machinery;
a resumed walk therefore retains exactly the prefix evidence and rechecks
its suffix. Their metadata identifies the original candidate independently
of the per-step lists and their changing check indices. Both property-solving
modes, program SMT dumps, and property numbering skip these internal claims:
a false candidate cannot become a program counterexample or change property
IDs.

After the base solver reports a loop complete, a separate candidate query
checks its accumulated obligations. A candidate is retained only with an
explicit Holds result; an absent, unevaluable, refuted, unknown, or unchecked
obligation supplies no evidence. Non-incremental property queries are cleared
before these independent assumption queries. The driver records the results
when a loop retires, filters every step's candidate list, and invalidates
retained steps and cached results just as before. Step rejection continues
to propagate across all remaining steps. A candidate rejected earlier is
not resurrected by retirement.

The existing induction call audit still excludes recursion and indirect
calls before a later step can supply a proof. Retiring all loops cannot
discharge an open recursion obligation; the base must supply that verdict.
The predecessor rule from #1218 remains essential: a loop retires only after
all top-level loops that can lead into it have retired. Inductively, the base
walk then covers every execution reaching the retiring loop, including every
arrival from its predecessors. Its discharged completion obligations cover
all remaining iterations. Every concrete header visit is consequently among
the visits represented by the candidate claim. If that claim is UNSAT, the
candidate holds at every header visit in every execution. A later step may
therefore assume it in the earlier loop's arbitrary-state transition without
needing the retired loop's step. Candidates lacking this evidence are removed.
No claim is made that a header predicate holds at other program locations;
the existing transition executes the loop's exit from a header satisfying it.

## Validation and growth

The false C variant defines a no-op `__VERIFIER_assert`, causing the producer
to propose x in [0,4). That predicate holds initially but fails at later
visits. The base rejects it when the first loop retires, and a violation on
the twelfth iteration of the later loop is still found. Runs with step caps
3 and 0 exercise rejection with and without step rejection. Both new C
programs have 32- and 64-bit RUN lines. A small native nondeterminism driver
returns seeds 0 and 1 for the unsigned input and permits 12 iterations of
the second loop. Both seeds were run for each program. Clang ASan/UBSan
executions return 0 for the safe program and abort
at reach_error for the false program, without sanitizer diagnostics
(ASan leak detection disabled under ptrace).

The extended `kinduction_incremental` C++ regression compares fresh and
resumed base claims at bounds 1, 2, and 4. Injected candidates cover a true
invariant, an interior-only failure that is true at entry and exit, a failure
only at the exit header, and an unevaluable width mismatch. A summarized
variant checks that all candidate evidence is rejected when header visits
are skipped. The test
also checks that internal failures cannot affect either property-solving mode.

At the same capped bound 7, in both bitnesses, the reproducer's final base
check count grows from 1 to 2, symbols stay at 1, and reported peak memory
stays at 42 MB (0% observed growth). These short runs on a loaded machine
are not useful speed measurements; the proof improvement is bound 8 versus
UNKNOWN through 16, not an absolute speedup claim. Repeated before/after runs and final validation
are pinned to CPUs 71–73. Verifier launches have a 300-second KILL timeout
and a build-only two-process gate. CTest runs have KILL caps of 600 seconds
(k-induction), 900 seconds (imported subset), and 2700 seconds (full suite).
Vereda CTest tests reserve four scheduler slots so the requested -j8 launch
also has at most two tests active. Timeout wrappers preserve the test
process group, including progress_flush's intentional group kill, and
resolve symlinks before locating the binary. The suite controller reaps
any remaining descendants before finishing.

Final k-induction suite: 309 passed, 0 skipped, 0 failed. All 24 finished-loop
RUNs passed, including the 12 existing false-program RUNs from #1225.
Imported k-induction subset: 174 passed, 205 skipped, 0 failed out of 379.
One skip reached the 300-second timeout (is_pointer_invariant_list); the other
204 were test-mode skips. Full Vereda suite: 3,648 passed, 5 test-mode skips,
0 failed out of 3,653. Both frontend_options and progress_flush pass with
the corrected validation wrapper; their earlier failures were harness
failures, not product regressions. All three required CTest runs exited 0.
The controller stopped and reaped remaining descendants after each suite
and confirmed none remained at final cleanup. The normal build/vereda ELF
binary was restored after validation. No merge, rebase, or commit was made.

Follow-up issues: prove candidate obligations through loop summaries so
summarized loops can supply complete header evidence; reconsider candidates
previously rejected by a step after their loop is completely base-checked;
export base-proved retired candidates in correctness witnesses (the existing
witness exporter still requires step evidence).
