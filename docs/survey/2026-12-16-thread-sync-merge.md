# Finite thread programs with SC synchronization

PR #1935 and PR #1934 extend the same finite-event construction. The merge
retains occurrence identities for creates in branches, loops and workers,
handle arrays and provenance checks, join results, thread/process exits and
per-thread unwinding. Mutex ownership, blocked prefixes, the global verifier
atomic lock and indivisible seq_cst atomics use that same ledger.

The central invariant is that the continuation after an instruction implies
its enabled event. A blocked mutex acquisition therefore cannot complete a
worker or satisfy a join, while every preceding assertion remains observable.
Join completion requires a selected live thread's enabled end event, its result
and the end-before-join clock constraint. Process exit still cuts off events
of other threads. Construction order orders the finite unwound occurrences,
including recursive calls; synthetic synchronization observations sharing one
instruction clock do not add a strict self-edge.

The SC encoder keeps the same-thread distinctness optimization and extends
read-source and last-write constraints to RMW and atomic-gate events. RMWs
cannot read from themselves. Shared cells retain complete pointer identities,
including resolved array offsets; abstract mutex identities stay separate from
their opaque storage bytes. The instruction admission rules accept private
scalar arrays and mutex storage, retain thread-local and pointer-escape checks,
and validate atomic ordering and scope instead of banning all atomic operations.

IR preparation preserves atomic function wrappers and opaque begin/end
builtins through optimization. Its supported pthread list includes both
pthread_exit and mutex operations. Unsupported atomic orders and operations
retain pre-optimization exclusion markers, including in unused expressions.
The independent sequential prefix fallback still stops at atomic markers.

The walker keeps all lifecycle completion/provenance obligations and installs
the synchronization capacity and invalid-operation checks after the complete
ledger has been constructed and constrained. The atomic term builder's entry
function context is initialized before walking main. Store auditing for handle
provenance coexists with the mutex storage checks; the older blanket prohibition
on handle overwrites would incorrectly reject legitimate loop reuse.

Four safe/false twins exercise loop-created mutex workers and handle arrays;
workers joined in a loop containing nested atomic regions and pointer results;
nested creates and joins with mutex-protected writes and pthread_exit results;
and branched loop creation of atomic worker entries containing seq_cst RMW
loops. Native replay completes real children in create order without data races.
The existing native harness compiles every new case with ASan and UBSan and
confirms normal exit for safe cases and the error hook for false cases.
The original two-iteration nested-region worker was reduced to one region per
joined worker to keep this regression small; worker loops are independently
covered by the RMW pair. This changes test size, not encoding or admission policy.

The imported selection first admits five FUTURE cases: unjoined threads can
use mutexes and atomic regions, and narrow atomic compound assignments can
unwind their compare-exchange retry loops. The full suite admits another 25
cases involving unjoined and nested threads, intermediate shared observations,
and atomic helper functions. These are promoted to CORE. Two translated tests
also carried obsolete expectations: the assertion-free github_1351 program is
safe, and github_10296_state_hashing_reject no longer passes the flags named in
its old error diagnostic. Their expectations now describe the programs actually
verified. None of these imported program bodies change.

Native validation covers all 148 SC C sources, the existing narrow-atomic lost
update replay, and five additional imported lifecycle replays: 154 checks. The
split-read and shared-counter counterexamples synchronize at LLVM access sites
without changing the program's original operations or assertions. Barriers force
the reported SC schedule and prevent native data races. The other three added
replays use the existing serial-worker helper. Native ASan/UBSan execution
confirms all eight new mixed-feature regressions, including their four failures.

Validation details and exact ctest summaries are recorded in REPORT.md. The
first broad run inherited a verifier address-space cap into native ASan replays;
those failures are rerun with the cap applied only at verifier launches.
No schedule bounds, timeout-dependent verdicts or new admission assumptions
were introduced. Unsupported domains and incomplete unwinding retain UNKNOWN.

Follow-up issues: none
