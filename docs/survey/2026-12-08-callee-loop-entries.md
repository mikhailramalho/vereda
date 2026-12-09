This records a change that was measured and not adopted (see
2026-12-09-callee-loop-real-tasks.md): no ReachSafety task is refused only
for a callee loop entered several times. Its code is not in the tree.

The inductive step now proves each static entry to an unnested callee loop.
The selector contains the header and the full call path from the entry function.
This distinguishes two calls through the same intermediate caller.
The driver requires every entry obligation to hold at the same bound.
Candidate removal still restarts all obligations, including entries sharing a header.

Each obligation walks the program from its initial state.
Earlier loop entries use the existing arbitrary-header transition.
The selected entry checks its first k iterations from that arrival, then runs
its own havoc and inductive hypotheses. Later loop entries cut the path.
Arguments and memory therefore come from the selected call's own pre-state.
A global written by an earlier call remains part of that arrival.
Recursion remains rejected by the call-graph audit.
Loops entered from loop bodies retain the existing bounded-inner-loop route.
The new route requires unnested entries outside loop bodies.

The interval_calls_contexts_safe test now requires SUCCESSFUL by k-induction
in 32-bit and 64-bit modes. A direct run proved it at bound 1.
Three new C tests cover different bounds through
a shared caller, a second-call-only violation, and state carried by a global.
The existing 150-iteration counterexample still requires UNKNOWN at bound 4,
but now requires the inductive step to be available.
The incremental formula test compares resumed and fresh steps for both calls
at bounds 1, 2, 4 and 7, for its safe and false machines.

The fresh Ninja build used LLVM 23 and CPUs 50-59 with 20 build jobs.
The final targeted CTest run passed 10 configurations in 2.47 seconds.
Its per-test wall times were 0.268-0.270 seconds and peak memory was 37-40 MB.
These are single-run measurements under the four-process gate, not a baseline comparison.
All 3 new C examples ran natively with ASan and UBSan without diagnostics.
The false examples exited through their intended assertion failures.
Leak detection was disabled because LeakSanitizer cannot run in this sandbox.

The full Vereda sweep ran 3473 configurations in 327.29 seconds.
It passed 3468, skipped 3 and timed out 2 harness checks.
The timeout wrapper initially created a separate process group.
It now uses --foreground so tests can kill their verifier children.
Both checks passed on rerun in 27.85 seconds. The combined result is
3470 passed, 3 skipped and 0 unresolved failures.
The k-induction subset ran 222 configurations in 25.65 seconds:
195 passed, 27 skipped and 0 failed. This includes the expanded formula test.
A direct recursive example at bound 1 still reports k-induction through
recursion as unsupported and returns UNKNOWN.
All verifier launches used gnutimeout -s KILL and at most 4 verifier processes.

Follow-up issues: Recursion and unnested-entry proofs for loops called from loop bodies remain outside this change. No new issue was filed because this job forbids gh.
