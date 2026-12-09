This records a change that was measured and not adopted (see
2026-12-09-callee-loop-real-tasks.md): no ReachSafety task is refused only
for a callee loop entered several times. Its code is not in the tree.

The first #1134 implementation kept one walk and solver per static call path.
This replaces the design in 2026-12-08-callee-loop-entries.md with one obligation
per reachable header. Discovery visits each function in 2 loop-body contexts,
without enumerating paths. Recursion remains rejected by the walk audit.
The existing single-entry and bounded-inner-loop routes remain available.

Every arrival at the selected header checks its first k iterations and then
its arbitrary-header step. Checks at the same source location are disjoined.
A violation in any arrival therefore refutes the combined obligation.
Fresh proof symbols distinguish the arrivals; their hypotheses are local.
The proof copies only its header arrivals and journals SSA bindings.
It restores bindings, facts, shadows and call context before the continuation.
The continuation uses the original arrival's transition, never a proof's havoc.
It assumes that header's candidates. Loop-body checks belong to header proofs;
checks outside loops remain ordinary checks. Local proof suffixes stop at loops.

An alloca or a call beyond known nonallocating verifier builtins triggers
separate fresh guards for prefix, arbitrary step and program continuation.
These 3 branches are exclusive, so proof-only allocations cannot constrain
another branch's shared memory metadata. State copies suffice without allocation.
This is a structural effect check, with no budgets or thresholds.
Candidate checks cover each entry and preservation. Dropping one restarts all
header obligations. Every obligation must hold at the same bound. Induction over
iterations and entries therefore justifies the assumed candidates; the combined
query is satisfiable exactly when at least one arrival's violation is satisfiable.
One checkpoint before the first arrival replays all arrivals at a new k.
Replay tests compare each check's satisfiability with independently fresh havoc;
the old single-entry tests still compare exact formulas.

Measurements used CPUs 50-59, LLVM 23, Bitwuzla and --k-induction --max-k-step 2.
Main was built from 101b64e19b1bbe5e1600233f1a95fce7deadbc63 under scratch/.
Wall time includes the C front end. Completed-run RSS comes from /usr/bin/time.
Numbers are medians of 3 sequential runs, except the single depth-10 timeout.
Depth 6: main UNKNOWN, 0.18 s, 44.26 MiB; combined proved, 1.27 s, 88.96 MiB.
Depth 8: main UNKNOWN, 0.31 s, 56.70 MiB; combined proved, 8.41 s, 189.36 MiB.
Depth 10: main UNKNOWN, 0.84 s, 112.55 MiB; combined timed out after 120 s.
Sampling /proc every 0.1 s observed a 510.37 MiB high-water mark at depth 10.
Its final external RSS was unavailable after SIGKILL.
Depths 6, 8 and 10 each performed 1 induction walk and started 1 solve.
Their first walks took 0.015, 0.101 and 0.473 s with 512, 2048 and 8192 symbols.
Depth 10 reported 122 MB before solving; its timeout was inside the solver.
Retained solvers are bounded by headers. Actual calls still cost work. This
change neither bounds SMT solving time nor summarizes expanded call graphs.

The depth-6 safe test requires 1 walk. Its false partner requires an inconclusive
step at k=1 and FAILED after reaching k=2. An allocation-suffix false test checks
the separate-branch route. The previous call regressions remain.
All 6 call examples ran natively with ASan and UBSan for choices 0 and 1:
12 runs had no diagnostics and false paths reached their intended assertions.
Leak detection was disabled because LeakSanitizer cannot run in this sandbox.
The fresh build used -j10. The final Vereda sweep passed 3476 and skipped 3
in 556.44 s. The k-induction subset passed 201 and skipped 27 in 14.36 s.
Neither suite had failures or timeouts. The interval-context safe test proves at
k=1. A recursive example at k=1 still reports unsupported recursion and UNKNOWN.
Runs used at most 2 verifiers, gnutimeout -s KILL, and CPUs 50-59.

Follow-up issues: Investigate the depth-10 SMT query with accumulated bounded loop results; recursion and loops entered from loop bodies remain outside the new route. This job forbids gh, so no issue was filed.
