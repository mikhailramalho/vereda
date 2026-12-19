# Thread invariants over the control product

Issue #1968 shape 2. Shape 1 (#1978) turns loops whose failing iterations
leave no trace into awaits. Threaded programs whose loops do change state
still end UNKNOWN or time out: k-induction refuses threads, and the SC walk
only covers finite bounds.

## Proof

`analysis/thread_invariant.cpp` computes one assertion per control state, a
tuple of each thread's position, call stack and wait flag, the owner of each
mutex, the spawned threads and the atomic-section holder. The assertion is a
set of constant facts: for the shared slot, integer globals; for each thread,
its SSA values, parameters and the contents of its integer allocas. A
worklist steps every enabled thread from every control state. Each arrival
drops facts on which two paths disagree. The fixpoint is closed under every
SC step by every thread, so it is an inductive invariant of the
interleavings; no state of it calls `reach_error`, and the program is safe.

Termination: facts only shrink, call stacks are acyclic (recursion is
refused), and each `pthread_create` site spawns at most once in any control
state (a second spawn abandons the proof). The product is finite.

Every step the analysis does not model abandons the proof: memory reached
other than a direct integer global or local, pointer stores, GEPs, heap,
undefined calls other than the ones below, weaker atomic orderings,
`invoke`, `switch`. Supported steps:

- integer arithmetic folded when all operands are known, unknown otherwise;
  the branch where `icmp eq/ne v, C` states equality learns `v == C`;
- loads, stores and seq_cst `atomicrmw` of integer globals and locals;
- `pthread_create` with a null attribute into a local handle, `pthread_join`
  with a null result, which waits for the child to end;
- `pthread_mutex_lock/unlock` on a zero-initialized global mutex: lock waits
  while another owns it, unlock by a non-owner abandons; `pthread_mutex_init`
  and `destroy` only on a free mutex;
- `pthread_cond_wait` releases the mutex and may reacquire it at any later
  step (spurious wakeups), so `signal` and `broadcast` need no effect;
- `__VERIFIER_atomic_begin/end`: only the holder steps; blocking or ending
  inside a section abandons;
- `__VERIFIER_nondet_*` yields an unknown value; `abort`, `exit` and `_Exit`
  end the process (no successor); `pthread_exit` ends the thread.

Main returning does not stop other threads, which only adds behaviours. Old
style declarations whose type differs from the call are resolved through
`ir::calledFunction`; entering a body still requires matching types.

## Driver

The proof runs once, at bound 1, under `--incremental-bmc` for unreach-call
when the walk found no violation and either left an open loop or was
incomplete. It does not use the walk, so it also covers a program the SC
encoding refuses and replaces by the sequential prefix walk (the module is
kept for it). A proof prints `Thread invariant excludes all error calls`,
clears the incomplete reason and answers TRUE.

## Measurements

60 s per task, main (cef239961) against this change, on a 30-task sample of
the ReachSafety-Concurrency TRUE tasks that the latest nightly run left
UNKNOWN or timed out (all five `13-privatized` ones, the rest drawn from
`goblint-regression` and `pthread*`).

| task | main | new |
| --- | --- | --- |
| 13-privatized_25-struct_nr_true | UNKNOWN (mutex inside a struct) | TRUE, 0.3 s |
| 13-privatized_52-refine-protected-loop2-small_true | timeout | TRUE, 0.3 s |
| other 28 | 18 timeouts, 10 UNKNOWN | unchanged |

Main has since learned to encode a mutex inside a struct, so it now proves
`struct_nr` itself; against current main the sample gain is the one task
`52-refine-protected-loop2-small`.

A static run of the analysis alone over all 259 such tasks proves four:
the two above and `pthread-wmm/rfi002_tso` and `rfi002_power...` (38-56
thousand control states), whose bound-1 walk does not end within 60 s, so
they still time out. The rest are refused at the heap (106), at
`reach_error` because constants are too weak (58), at loops spawning threads
into arrays and other GEPs (about 50), or explode.

Soundness screen: the analysis alone over all 384 ReachSafety-Concurrency
FALSE tasks proves none. It runs out of time on 58 of them (mostly
`pthread-wmm`). The 26 of those the nightly run answers FALSE were rerun at
60 s with both builds: one FALSE and 25 timeouts each, so the proof, which
runs only after an inconclusive bound-1 walk, costs no FALSE answer there.

Tests: twins for atomic sections, `pthread_mutex_init`, nondet values,
`exit` with equality refinement, `pthread_exit`, `atomicrmw` and a mutex
inside a struct (main now proves the safe one itself), plus the earlier condition-wait and lock-reset tests. Main
times out on each new safe twin. The native suite runs them all under ASan
and UBSan: each false twin reaches `reach_error` (a forced join gives the
struct-mutex schedule), each safe one exits cleanly, with a mutex standing
in for the atomic section. Five tests the SC walk refuses
(`sc_destroy_unknown`, `sc_posix_cond_binding_unknown`,
`sc_sync_reinit_unknown`, `sc_unsupported_loop`, `sc_unsupported_recursion`)
call no error function; they now answer TRUE instead of UNKNOWN.

Follow-up issues: none
