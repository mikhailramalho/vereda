# Mutex semantics in programs with one thread

Used mutex and mutex-attribute declarations now select the existing SC
synchronization ledger even without a pthread_create call. The driver disables
sequential proof shortcuts for these programs. The walker keeps sequential
memory and ordinary library-call handling, and records synchronization events
with clocks fixed by program order. Selecting the whole concurrent memory walk
instead rejected aggregate initialization and ordinary library calls in existing
CORE programs; synchronization does not require those restrictions with one
thread. The ledger represents main as thread zero and uses the same type,
owner and recursion-depth transitions as threaded programs. No second mutex
model is introduced. Raw accesses and opaque writes to modeled mutex storage
are rejected rather than leaving stale synchronization state.

A NORMAL or DEFAULT self-lock has no continuation. Deadlock checking retains
its waiting event. The single-threaded termination property reports a blocking
lock as nontermination, while preserving the existing no-trace loop checks. ERRORCHECK returns EDEADLK for self-lock, EBUSY for a busy
trylock and EPERM for an unheld unlock. Recursive acquisitions increase depth;
the final unlock releases ownership and an extra unlock returns EPERM.

The C initialization wrapper forwards the target ABI size and alignment to
the existing initializer transition. This keeps heap mutexes behind pointer
loads and helper arguments within the same storage admission rules, without
guessing a mutex extent from allocation size. All local mutex subobjects are
registered before calls, so forwarding through the wrapper preserves their
identity.

The existing condition hooks are used by the sequential condition-wait wrapper
so its release and reacquisition operate on the same mutex state. Condition
destruction marks its ledger state dead and rejects active waits. This preserves
the existing allocation and no-trace termination regressions.

The shared attribute model also implements gettype by reading its existing
ledger state and writing the result through the ordinary memory interface.
This closes the missing operation used by the imported ERRORCHECK regression.

Regression pairs cover the three issue examples at both pointer widths, with
additional DEFAULT and deadlock cases. Native sanitizer replay uses Clang 21
because the installed Clang 23 lacks 32-bit sanitizer archives. Native 32-bit
direct execution is blocked by the environment with SIGSYS. Replaying all new
32-bit binaries with qemu-i386 agrees with the expected results. 64-bit replay checks
blocking or the expected exit status with leak detection disabled because
LeakSanitizer cannot inspect processes here.

The final targeted CTest run passed all 37 variants, including the existing
CORE allocation and termination tests, the threaded ERRORCHECK pair and the
two imported tests promoted from FUTURE. The corrected heap allocation test
also reaches its intended failing assertion natively under ASan and UBSan.

The Vereda shards reached their outer limits, so unfinished cases
were continued in bounded batches. The complete inventory has 7,818 passes
and 145 existing FUTURE/KNOWNBUG skips, with no skipped CORE cases or unresolved
failures. All 151 mutex-related variants pass after the final private-field
lifetime check. The imported 19-case sample passes, retaining ten unrelated
skips. Native CI replay includes the ten new single-threaded programs and
checks expected blocking using subprocess timeouts.

Follow-up issues: none
