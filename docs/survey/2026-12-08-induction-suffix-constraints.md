# Resume induction after suffix constraints (#1078)

The inductive step now pushes a solver scope at its walk checkpoint.
The checked iteration and its suffix assert their constraints in that scope.
The next bound pops it before restoring the prefix and walking new iterations.
This retracts allocation layout facts and solver-local discharge lemmas.
Rollback advances the epoch to invalidate walk SAT caches.
BMC retains its constraints-epoch guard.

Memory checkpoints also save the layout frontier, lazy base and size tables,
published base rows, and existing objects' layout flags. Rollback clears
address conversion caches. Base-address and memory-array symbol counters keep increasing.
Array definition equations are recorded separately. They define immutable
terms, so rollback reasserts suffix equations outside the popped scope.
Cached reads then keep their definitions. Solver renewal restores this split.

Assumption literals were not implemented. Push/pop gives every existing
walk query and final solver query the same active constraints without adding
an assumption argument to each query site. Camada already supports this.

The safe rebuild example now needs k = 3; its former interval assertion
was proved by a candidate at k = 1. Its false partner still finds a violation.
New safe and false C tests allocate in the suspended caller after return.
The C++ test compares resumed and fresh formulas at k = 1, 2, 4, 7, and
compares each check's SAT answer with a separate fresh solver for both suffix locations.
It also tests rollback and renewal with cached array definition equations.

Measurements used LLVM 23, Bitwuzla 0.11.1, ILP32, CPUs 70-79, four processes
at most, and gnutimeout -s KILL 300. Both binaries ran --k-induction with
--max-k-step 21. SV tasks also used properties/unreach-call.prp.
Numbers below sum printed induction walk/solve seconds, rounded to 1 ms.
The baseline was HEAD with one guard diagnostic. Each task ran once per binary.
scratch/per-bound.csv has every bound.

kinduction_rebuild_safe.c, bounds 1,2,3: walk 0.002 -> 0.001 s;
solve 0.008 -> 0.004 s. Verdict SUCCESSFUL. Total 0.023 -> 0.028 s.
kinduction_rebuild_false.c, bounds 1,2,3: walk 0.002 -> 0.001 s;
solve 0.016 -> 0.008 s. Verdict FAILED. Total 0.033 -> 0.033 s.
loops/compact.c, bounds 1,2,4,8,16,21: walk 0.007 -> 0.004 s;
solve 0.060 -> 0.024 s. Verdict UNKNOWN. Total 0.080 -> 0.049 s.
Its peak memory rose from 43 to 44 MB. Every later step now resumes.
memsafety-cve/libsndfile.c, bound 1: walk 0.001 -> 0.001 s;
solve 0.002 -> 0.003 s. Verdict SUCCESSFUL. Total 0.010 -> 0.022 s.
This heap task hits the guard but has no reach-error target. It does not
exercise retention across bounds; reachability is not its listed property.
No retained-solver slowdown was observed on compact. These short runs do
not assess the query-sequence spikes in #1151. The slower totals above
are reported even where no retained query sequence was exercised.

Discovery walked 1026 loop/heap inputs at bounds 1 and 2 with SMT dumping.
Only compact supplied a nontrivial repeated reachability-step measurement.
Allocation within a loop, unsupported loop shapes, and invariant generation
were not changed. No solver renewal heuristic or query budget was added.

Validation: fresh Ninja build passed. k-induction: 193 passed, 27 skipped, 0 failed.
Vereda: 3466 passed, 5 skipped, 0 failed. Both suites used a four-verifier cap.
All 36 native ASan/UBSan cases passed; intentional assertion exits were allowed.

## Not adopted

The change kept the step's suffix constraints in a solver scope (push on
checkpoint, pop on rollback), and moved lambda select definitions out of the
constraint list so that rollback could replay them outside the scope. The
saving was 4 to 40 ms per task in total. Against it: the definition change
reaches every BMC run, not only the step; definitions created in a retracted
scope are re-asserted for good, so they accumulate across bounds; and the
retained Bitwuzla would run under push/pop, where #1151 showed how much its
learned array lemmas depend on the query sequence. #1078 stays open for a
design with a measured gain. The patch is not in the repository.

Follow-up issues: none new; #1078 remains open.
