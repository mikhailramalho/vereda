# Thread program semantics audit for #49

Auditing the three requirements in #49 (`docs/plan.md` §8.5) on `ad96412ce`
confirmed that finite SC thread-program semantics, `__VERIFIER_atomic_*`
locking, and mandatory unwinding coverage on `pthread_create` loops (including
with `--no-unwinding-assertions`, `--no-incremental-bmc`, and `--k-induction`)
are already implemented, while uncovering two remaining gaps:

1. **Exiting a thread via `pthread_exit` while holding the verifier atomic lock
   produced wrong `VERIFICATION SUCCESSFUL` verdicts.** Because `pthread_exit`
   is `noreturn`, its basic block terminates in `unreachable` rather than `ret`.
   `balancedAtomicFunction` only checked nonzero depth at `ReturnInst`, so a
   thread calling `pthread_exit` inside `__VERIFIER_atomic_begin()`, inside a
   `__VERIFIER_atomic_*` function, or through a helper called from an atomic
   region kept `atomicBalanced = true`. The resulting unclosed `AtomicBegin`
   blocked every subsequent event in other threads (such as `pthread_join` or
   an unjoined worker), silently pruning reachable assertions. The same gap
   affected `atomicBalanced = false` (where `atomicInvalid` was only recorded at
   top-level `ReturnInst`), `finishThreads` (which skipped `atomicInvalid` when
   `atomicBalanced` was true), and `analysis::provesRaceFreedom` (which admitted
   `pthread_exit` regardless of open atomic depth).
2. **POSIX `_exit` and threaded `abort` process-termination handling.**
   Threaded calls to `_exit` threw `unmodelled threaded call _exit`, and
   threaded `abort` fell through to the sequential `leaks` handler instead of
   recording a process-terminating event in `processExits`.

## Changes

- **`src/walker/walker.cpp`**:
  - In `threadInstruction` (`atomicRegions && !atomicBalanced`), treat library
    `pthread_exit` calls like top-level `ReturnInst` so the atomic lock gate
    remains a `Read` and pushes `owner != 0` to `atomicInvalid`.
  - In `threadCall` (`pthread_exit`), when `atomicRegions && atomicBalanced`,
    compute the current atomic nesting depth across `callStack` and push
    `guard` to `atomicInvalid` whenever `depth > 0`.
  - In `finishThreads`, always check `atomicInvalid` (empty in valid balanced
    programs).
  - Add `"_exit"` and `"quick_exit"` alongside `"_Exit"` in threaded and
    sequential termination handlers (`call`, `endCall`, `singleThreadMutexes`).
  - Handle threaded `abort` in `processExit(guard, st, /*normal=*/false)` with
    `ProcessExit { event, normal }`: all process exits (including `abort`)
    constrain other threads' clocks, exclude deadlock, and prevent mutex
    section collapse, while only normal exits (`main` return, `exit`, `_Exit`,
    `_exit`, `quick_exit`) trigger `valid-memsafety` leak checks and TLS root
    capture.
- **`src/analysis/race.cpp`**:
  - Refuse `pthread_exit` in `provesRaceFreedom` when `state.depth > 0` so
    open atomic regions fall back to the SC walker.

## Verification

Eight new regression tests in `tests/vereda/` cover `pthread_exit` inside
`__VERIFIER_atomic_begin` (for both `unreach-call` and `no-data-race`), inside a
`__VERIFIER_atomic_*` function, inside a helper called from an atomic region,
inside an unbalanced atomic region, from `main` while holding the lock, an
unreachable `pthread_exit` inside a balanced atomic region (still `SUCCESSFUL`),
and a safe/false pair for POSIX `_exit` in a worker thread.

All eight tests compile cleanly with `-DVEREDA_NATIVE -fsanitize=address,undefined`
and the three runnable native tests match their expected exit codes (`0` for
safe, `42` for false). All 157 atomic, lifecycle, and SC unit tests in `vereda`,
and all 809 tests in `esbmc-unix` and `esbmc-unix2` pass with zero regressions.

Follow-up issues: #47, #51
