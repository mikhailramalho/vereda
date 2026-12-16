# Finite thread-program semantics for #49

The 2026-12-11 recommendation and the 2026-12-16 first-milestone survey
were read before implementation. This implements the later-work item for
finite thread programs; it retains the walker's guarded event collection and
the per-read source-clock SC consumer. It adds no schedule, round, context,
or fairness bound. Shared user data consists of initialized scalar globals and resolved scalar
cells of fixed global arrays.
Locks, LLVM atomics, verifier atomic blocks, heap operations, escaped stack
accesses, and race-freedom properties remain outside this change.

## Thread occurrences, handles, and joins

A create is a guarded occurrence. A work queue collects its worker once, then
collects any further workers that occurrence creates. Worker bindings and facts
are isolated even when several occurrences use the same LLVM function. A spawn
edge requires the creator's event before the child's first event. Creates in
conditional and nested branches, helpers, workers, and bounded loops therefore
use the same event mechanism. Each worker starts with the initial global-memory
state; shared reads always use fresh SC observations, never the constructor's
sequential memory contents. Worker arguments may carry computed integer values through pointers, null, or
resolved global addresses; resolved null default attributes and resolved start
functions remain required. Private storage cannot escape through arguments.

Handles are opaque occurrence identities. Scalar handle slots may be reused,
copied, aliased through private pointers, merged by phis, stored in scalar
globals, and passed through ordinary helpers. A shared output handle write is an
ordinary SC write at the create event. A provenance audit follows SSA, scalar
copies, helper parameters and returns, and refuses numeric observations. This
prevents the verifier's small internal identities from becoming invented native
pthread_t values. Definitions are audited as well as uses: nonzero numeric
initializers, numeric scalar stores, partial writes, mixed numeric phi/select
arms, and numeric helper arguments or returns refuse. Zero is an invalid
sentinel, never a completed join. Private handle reads also carry initialization
obligations with separate attempted/completed guards. LLVM's synthetic
uninitialized definitions stay uninitialized in this metadata; a later create
initializes the slot. This blocks an uninitialized slot from guessing another
live occurrence's identity without rejecting a valid create. Fixed private handle arrays use the same per-cell provenance rules. Shared
array accesses must resolve to whole declared scalar elements.

Joins are collected in every thread and resolved after all workers have been
collected. A completed join selects the identity read from its handle, requires
an enabled earlier create, excludes self-join and an earlier successful join of
that occurrence, and requires the selected worker's end before the join. The
return code is zero. A resolved null result pointer discards the result, including when forwarded
through a helper parameter. A non-null private result slot receives a symbolic pointer
constrained to the selected worker's guarded return or pthread_exit value.
Observed results must stay in the nonprivate pointer domain; dereferencing
unsupported addresses still refuses. A discarded result is never read and
needs no artificial restriction on an unused LLVM undef return.

A join has both an attempted-prefix guard and its completed-event guard.
Invalid-lifecycle admission is checked on the former; successful continuation
requires the latter. Otherwise the completion constraint itself would hide an
invalid join's coverage obligation. Invalid/double joins cannot certify TRUE
or manufacture an assertion after an invented successful return. Valid blocking
joins stop their continuations without constraining earlier failures or forcing
unrelated workers to finish. Conditional joins on alternative paths remain
mutually exclusive.

## Termination and finite coverage

An ordinary helper return resumes its caller. A guarded lifetime obligation
rejects returning the helper's own automatic storage while permitting a caller's
live private storage or a forwarded join result. A worker return ends that worker;
pthread_exit from any helper ends the entire calling thread and supplies its
result. Main's pthread_exit leaves its children runnable. Main's return and
exit, _Exit, or quick_exit end the process: every enabled event in another
thread must precede that exit. Prefix continuation choices can stop main before
return while another thread runs, which preserves all valid unjoined-child
failures before process termination. A process-exiting worker cannot complete a
join that would resume main afterward. Registered termination handlers remain
unsupported through their registration APIs.

Loops and ordinary recursion use the existing walker unrolling and coverage
checks. They are visited separately in every thread. Array summaries, folded
iteration replacement, stateless-loop shortcuts, and sequential resumable
checkpoints cannot skip threaded events. A larger incremental bound rebuilds
the whole event ledger and solver state. Loop and recursive-call cuts remain
mandatory even with --no-unwinding-assertions. Recursive thread creation also
has an ancestry-depth obligation so an unbounded population cannot make the
constructor diverge or silently disappear.

TRUE requires UNSAT for every program violation and every coverage cut, after
SC constraints are installed. An explicit insufficient bound returns UNKNOWN
without a violation witness; incremental BMC deepens and returns UNKNOWN at its
configured cap. SAT program checks still give genuine finite SC prefixes. Text
counterexamples retain clock order and name every step's thread.

## Acceptance

Fourteen safe/false pairs exercise nested conditional creates, nested workers,
worker/helper joins and zero return codes, copied/shared/conditional handles,
private pointer aliases, join values, pthread_exit from a helper and main,
process exit, unjoined workers, bounded creation loops, worker loops, ordinary
recursion in main and workers, and recursive finite spawn chains. Nine admission fixtures check insufficient bounds (also with unwinding
assertions disabled), duplicate joins, numeric phi/store/helper definitions,
partial-byte overwrites, private/shared uninitialized handles, and helper-local pointer escapes. Former finite exclusions are now admitted; genuinely unbounded
loop/recursion fixtures retain UNKNOWN with a small explicit maximum depth.

All 37 new C cases were compiled and run with address/undefined sanitizers. The
shared native harness completes each callback before create returns, forcing
the false twin's documented child-first schedule without native data races.
A cleanup handler also completes the handshake when a callback uses
pthread_exit. All fourteen false twins exit through reach_error; all safe twins
finish without a sanitizer diagnostic. The invalid-handle admission fixtures' native branches exercise valid joins,
because corrupted or repeated POSIX joins are outside the admitted contract.
The uninitialized-handle fixture's native nondeterminism selects its valid
creation branch.

The imported concurrency selection has 386 tests. Imported bodies and expectations are unchanged: edits are only MODE
and recorded-verdict lines. Field-sensitive-warning and forward-condition
message expectations retain FUTURE mode; their actual safety verdicts are right.

| Imported test | Main | Change |
| --- | --- | --- |
| esbmc-unix2/01_pthread27 | UNKNOWN | TRUE |
| esbmc-unix2/01_pthread28 | UNKNOWN | TRUE |
| esbmc-unix2/01_pthread34 | UNKNOWN | TRUE |
| esbmc-unix2/01_pthread38 | UNKNOWN | FALSE |
| esbmc-unix2/01_pthread39 | UNKNOWN | FALSE |
| esbmc-unix2/01_pthread42 | UNKNOWN | FALSE |
| esbmc-unix2/01_pthread45 | UNKNOWN | FALSE |
| esbmc-unix2/01_pthread46 | UNKNOWN | FALSE |
| esbmc-unix2/01_pthread5 | UNKNOWN | TRUE |
| esbmc-unix/00_race07 | UNKNOWN | FALSE |
| esbmc-unix/02_race01 | UNKNOWN | TRUE |
| esbmc-unix/race_guard_cond_write | UNKNOWN | TRUE |
| esbmc-unix/race_guard_merge_clobber | UNKNOWN | FALSE |
| esbmc-unix/race_guard_merge_clobber_int | UNKNOWN | FALSE |
| esbmc-unix/race_guard_nested_cond | UNKNOWN | TRUE |
| esbmc-unix/race_guard_other_write | UNKNOWN | FALSE |
| esbmc-unix/race_guard_self_clear | UNKNOWN | FALSE |
| esbmc/field_sensitive_ssa_threads | UNKNOWN | TRUE |
| esbmc/github_10189_thread | UNKNOWN | FALSE |
| esbmc/github_10189_thread_safe | UNKNOWN | TRUE |
| esbmc/github_8047_thread | UNKNOWN | FALSE |
| esbmc/github_8047_thread_safe | UNKNOWN | TRUE |

The ten new TRUEs follow from finite invariants: private fields sum to three;
a single writer leaves x in {0,1} or g in {0,-100}; receive can become true only
after n was set true; conditional writes preserve x in {0} or {0,1}; private
worker assertions are constant; observing lock implies the preceding g=1;
and the assertion-free data increment program has no violating reachability
check. These are SC reachability results, not race-freedom claims.

Ten changed assertion FALSEs were replayed with forced schedules and sanitizers.
For merge_clobber, read the initial receive in the worker's branch, perform the
main write, then read receive in the assertion. For self_clear, put that write
between the two loop iterations. For other_write, write before both iterations.
For pthread46, pause one worker after its increment and let another increment
again before checking s==1. LLVM load/store hooks serialize shared accesses
under a mutex, so these replays do not depend on native C data races. The
uninitialized local choices in github_8047 and pthread27 are explicitly
initialized in replay copies. The two pre-spawn violations replay as a zero
VLA bound and a null output handle pointer, respectively.

Runner ERROR entries remain 211 on both sides, and are not proofs. No wrong
answer was found in this selection.

## The prescribed 60-task sample

Selection matches the first-milestone survey: the first 60 active unreach-call
YAML tasks in sorted pthread directory/name order, excluding pthread-wmm.
Both binaries use each task's data model, a 60-second kill timeout, an 8 GiB
address-space cap, and one verifier at a time within the sample. Every paired
verdict is unchanged: 58 UNKNOWN, one correct FALSE, one compile error, zero
TRUE, zero timeouts, and zero wrong answers. The compile error remains
atomic-qual-cast. The sole FALSE is the capacity-one barrier prefix with argc=1
and nondeterministic top=1; a native sanitizer replay confirms it.

| Task | Expected | Main | Change |
| --- | --- | --- | --- |
| pthread/bigshot_s | TRUE | UNKNOWN | UNKNOWN |
| pthread/butterfly | TRUE | UNKNOWN | UNKNOWN |
| pthread/fib_safe-10 | TRUE | UNKNOWN | UNKNOWN |
| pthread/fib_safe-11 | TRUE | UNKNOWN | UNKNOWN |
| pthread/fib_safe-12 | TRUE | UNKNOWN | UNKNOWN |
| pthread/fib_safe-5 | TRUE | UNKNOWN | UNKNOWN |
| pthread/fib_safe-6 | TRUE | UNKNOWN | UNKNOWN |
| pthread/fib_safe-7 | TRUE | UNKNOWN | UNKNOWN |
| pthread/fib_unsafe-10 | FALSE | UNKNOWN | UNKNOWN |
| pthread/fib_unsafe-11 | FALSE | UNKNOWN | UNKNOWN |
| pthread/fib_unsafe-12 | FALSE | UNKNOWN | UNKNOWN |
| pthread/fib_unsafe-5 | FALSE | UNKNOWN | UNKNOWN |
| pthread/fib_unsafe-6 | FALSE | UNKNOWN | UNKNOWN |
| pthread/fib_unsafe-7 | FALSE | UNKNOWN | UNKNOWN |
| pthread/lazy01 | FALSE | UNKNOWN | UNKNOWN |
| pthread/queue | FALSE | UNKNOWN | UNKNOWN |
| pthread/queue_longer | FALSE | UNKNOWN | UNKNOWN |
| pthread/queue_longest | FALSE | UNKNOWN | UNKNOWN |
| pthread/queue_ok | TRUE | UNKNOWN | UNKNOWN |
| pthread/queue_ok_longer | TRUE | UNKNOWN | UNKNOWN |
| pthread/queue_ok_longest | TRUE | UNKNOWN | UNKNOWN |
| pthread/reorder_2 | FALSE | UNKNOWN | UNKNOWN |
| pthread/reorder_5 | FALSE | UNKNOWN | UNKNOWN |
| pthread/singleton | FALSE | UNKNOWN | UNKNOWN |
| pthread/singleton_with-uninit-problems | TRUE | UNKNOWN | UNKNOWN |
| pthread/stack-1 | TRUE | UNKNOWN | UNKNOWN |
| pthread/stack-2 | FALSE | UNKNOWN | UNKNOWN |
| pthread/stack_longer-1 | FALSE | UNKNOWN | UNKNOWN |
| pthread/stack_longer-2 | TRUE | UNKNOWN | UNKNOWN |
| pthread/stack_longest-1 | FALSE | UNKNOWN | UNKNOWN |
| pthread/stack_longest-2 | TRUE | UNKNOWN | UNKNOWN |
| pthread/stateful01-1 | FALSE | UNKNOWN | UNKNOWN |
| pthread/stateful01-2 | TRUE | UNKNOWN | UNKNOWN |
| pthread/sync01 | TRUE | UNKNOWN | UNKNOWN |
| pthread/triangular-1 | TRUE | UNKNOWN | UNKNOWN |
| pthread/triangular-2 | FALSE | UNKNOWN | UNKNOWN |
| pthread/triangular-longer-1 | TRUE | UNKNOWN | UNKNOWN |
| pthread/triangular-longer-2 | FALSE | UNKNOWN | UNKNOWN |
| pthread/triangular-longest-1 | TRUE | UNKNOWN | UNKNOWN |
| pthread/triangular-longest-2 | FALSE | UNKNOWN | UNKNOWN |
| pthread/twostage_3 | FALSE | UNKNOWN | UNKNOWN |
| pthread-C-DAC/pthread-demo-datarace-1 | TRUE | UNKNOWN | UNKNOWN |
| pthread-C-DAC/pthread-demo-datarace-3 | FALSE | UNKNOWN | UNKNOWN |
| pthread-C-DAC/pthread-finding-k-matches | TRUE | UNKNOWN | UNKNOWN |
| pthread-C-DAC/pthread-numerical-integration | TRUE | UNKNOWN | UNKNOWN |
| pthread-atomic/dekker-unfair | TRUE | UNKNOWN | UNKNOWN |
| pthread-atomic/dekker | TRUE | UNKNOWN | UNKNOWN |
| pthread-atomic/lamport | TRUE | UNKNOWN | UNKNOWN |
| pthread-atomic/peterson | TRUE | UNKNOWN | UNKNOWN |
| pthread-atomic/read_write_lock-1 | TRUE | UNKNOWN | UNKNOWN |
| pthread-atomic/read_write_lock-2 | FALSE | UNKNOWN | UNKNOWN |
| pthread-atomic/szymanski | TRUE | UNKNOWN | UNKNOWN |
| pthread-atomic/time_var_mutex | TRUE | UNKNOWN | UNKNOWN |
| pthread-atomic-qualifier/atomic-qual-cast | TRUE | compile error | compile error |
| pthread-barrier/unreach-reachable-capacity-arithmetic | FALSE | UNKNOWN | UNKNOWN |
| pthread-barrier/unreach-reachable-capacity-input-function | FALSE | UNKNOWN | UNKNOWN |
| pthread-barrier/unreach-reachable-capacity-input-scanf | FALSE | UNKNOWN | UNKNOWN |
| pthread-barrier/unreach-reachable-capacity-input-single | FALSE | FALSE | FALSE |
| pthread-barrier/unreach-reachable-capacity-input-worker | FALSE | UNKNOWN | UNKNOWN |
| pthread-barrier/unreach-reachable-capacity-pointer | FALSE | UNKNOWN | UNKNOWN |

Exported violation witnesses were not independently validated. Unsupported
programs and properties remain UNKNOWN; skipped/error tests provide no proof
of their property. This change completes finite scalar thread-program
semantics under the existing SC dialect, without claiming general pthread,
weak-memory, heap-sharing, or unbounded-population verification.

## Review rework

The review cases using three creates into a handle array now give TRUE for the
fully joined safe program, FALSE when the third join is absent, and FALSE for
the fully joined wrong sum. The recursive computed return observed through
pthread_join now gives TRUE. These verdicts hold both by default and with
--unwind 5. The unbounded nondeterministic worker keeps UNKNOWN with an explicit
insufficient bound, and the default incremental run now reaches its configured
cap and returns UNKNOWN. Thread-ledger rebuilding uses doubled depths rather
than rebuilding every intermediate depth; program order also removes redundant
same-thread clock-distinctness constraints. Neither change discharges a coverage
obligation or introduces a schedule bound.

The reasoning, added regression pairs, native replays, and refreshed validation
are recorded in [the review rework survey](2026-12-16-finite-thread-program-rework.md).
The imported concurrency selection has two additional improvements:
array_loop_summary_threads changes from UNKNOWN to TRUE, and
array_loop_summary_threads_fail from UNKNOWN to FALSE. Native sanitizer replays
confirm both, including a pause between the two writes for the FALSE case.
The prescribed 60-task sample remains unchanged: 58 UNKNOWN, one correct FALSE,
one compile error, and no TRUE or timeout.

Follow-up issues: none
