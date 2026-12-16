# First concurrency milestone for #49 / #25


## Built against the recommendation

The full 2026-12-11 survey, plan section 8 and architecture were read first.
The survey's eager SC partial-order/source-clock recommendation was implemented.
There was no substantive conflict with the task brief. Its prefix and internal
thread-trace foundation are included now; broader property/lifecycle work is
not pulled forward from the later-work list.

The existing walker remains the hub. It collects guarded finite events and
fresh shared read bits, retaining local SSA computation, branch exploration,
checks and solver machinery. The new consistency consumer supplies compatible
read-from choices, initialization, local order, create/join dependencies and
from-read constraints through per-read source clocks. The ledger can serve a
future rank-array or sorting consumer; neither is implemented. No schedule or
round bound limits a proof.

Admission covers loop-free nonrecursive workers, resolved entries, unconditional
main creates with distinct scalar handles, main joins discarding return values,
initialized whole integer/floating-point globals and private scalar computation. Worker arguments
are null or global addresses; create attributes are null. Handle values remain
opaque and cannot be inspected numerically or overwritten. These conservative
lifecycle checks leave general handles/joins/arguments to the recommended next
step. Ordinary shared loads/stores follow an explicit SC dialect, without a
C11 data-race-freedom claim.

Reached heap operations, escaping stack addresses, loops/recursion, locks,
verifier atomic functions/blocks, LLVM atomics, conditional/missing lifecycle
operations, other pthread calls and memory outside the scalar domain give
UNKNOWN. Pre-optimization markers prevent unused excluded operations from
vanishing. Shared observations bypass sequential load caches. Text
counterexamples use model-clock order and identify their threads.

## Finite executions and prefixes

The existing LLVM walker collects each main/worker instance once, in local CFG
reverse postorder, with its own bindings and facts. Every non-phi instruction
has a fresh continuation choice and clock. Continuation choices strengthen the
existing path guard; branch arrivals and call returns propagate that guard.
Consequently a stopped path cannot resume after a failed assume or skipped
instruction. All-true continuation choices include every complete execution.
Every finite safety prefix is included as well, without requiring other
threads to finish. There is no fairness assumption.

A worker's first event requires its create. Completing a main join requires a
worker end whose guard is the disjunction of its return guards. Strict clock
edges order create before worker start and worker end before join. A blocked
join therefore prevents its continuation, but cannot constrain an earlier
check or force another thread to complete. Missing joins, conditional lifecycle
operations and unsupported operations conservatively refuse the program.

## Read sources and linearization

An event records guard, thread, occurrence/program-order position, object,
access width, value and trace position. Shared objects are whole initialized
scalar globals at offset zero. Shared reads receive fresh *bits*, decoded by
the existing encoder for local computation; construction-time memory never
supplies their values. Immutable initialization supplies a write at clock zero.

For an enabled read r, choose initialization or an enabled compatible write w.
Equate r's bits with w's bits and the per-read source clock with w's clock;
require source < clock(r). For every enabled compatible write u before r,
require clock(u) <= source. Thus the source is exactly the latest write before
r. Source clocks avoid enumerating triples of reads, sources and intervening
writes. Communication-event inequalities and write pairs are quadratic rather
than cubic; local order uses a linear chain.

Within each thread, construction order is topological, including synchronous
helper calls and alternative branches. Its clock chain also places disabled
events, which can always be inserted without constraining the active SC order.
Enabled same-object events involving a write have distinct clocks. Other ties
are between independent events and can be broken arbitrarily. Sorting active
events by clock therefore yields a feasible SC execution of the enabled
prefixes. Conversely, every finite SC execution admits such clocks and sources.
The 64-bit clocks use strict unsigned comparisons, without arithmetic or wrap;
the finite in-memory event ledger cannot exhaust their domain. There is no
schedule, context or round cap.

Existing checks retain their executed-prefix guards and use deferred read
operands. UNSAT of their violation formulas covers every branch and SC schedule
of the admitted finite program. An empty violation disjunction is identically
false. SAT gives an executable violating prefix; the text counterexample orders
steps by model clocks and names each step's thread.

## Conservative admission

Whole scalar globals and private scalar locals are the initial memory domain.
Only direct main creates with default attributes and distinct scalar handles,
main joins discarding return values, and null/global worker arguments are
admitted. Handles are opaque internal identities: loads may feed joins, but
numeric observations or overwrites refuse instead of exposing invented C values.
General handle/lifecycle behavior belongs to the survey's next milestone.

Heap operations, escaping stack pointers, reached loops/recursion, locks,
verifier atomic functions/blocks, LLVM atomics, other pthread operations,
aggregate/symbolic shared addresses and unknown external effects refuse.
Markers inserted before optimization preserve excluded operation execution even
when their unused results would otherwise disappear. Ordinary shared loads and
stores are retained across optimization as volatile IR observations, implementing
the declared SC dialect without asserting C11 data-race freedom.

## Acceptance and regression

Ten safe/false pairs cover overwrites, immediate children, main/worker
communication, alternative branches, false-assume prefixes, coherence,
multiple workers, repeated entries, and floating-point/Boolean storage bits.
TRUE arguments are in the test comments. Twenty exclusion cases include
unused unsupported operations, opaque handles and byte library operations.
Every new C case is compiled with address/undefined sanitizers and replayed
through a native pthread harness that waits for child completion or an
assume-stopped prefix before create returns. Blocked-writer properties are
observed before the unreachable join, so native thread cleanup does not affect
the violating prefix. All ten FALSE schedules fail natively; safe and exclusion replays
complete without an assertion or sanitizer failure. Leak detection is disabled
because the execution environment cannot support its ptrace requirement;
address and undefined-behavior checks remain enabled.

The imported concurrency regex selects 383 tests. Main and change retain the
same 210 runner ERROR entries and other existing skipped limitations; these are
not proofs. The complete verdict-change list is:

| Test | Main | Change | Assessment |
| --- | --- | --- | --- |
| esbmc-unix/02_race01 | UNKNOWN | TRUE | No assertions; every finite SC prefix is safe. Races are not the checked reachability property. |
| esbmc-unix2/01_pthread39 | UNKNOWN | FALSE | Writer may run before reader asserts zero; confirmed by a forced native schedule. |

No new wrong TRUE was found. Both tests were promoted from FUTURE. Forced
native schedules confirm their reachability outcomes; their imported callback
bodies remain unchanged. The existing joined-child assertion test now returns
FALSE and was confirmed natively.
`assume_range_dead_unsupported` now correctly gives UNKNOWN for reached loops in
a threaded input; `output_unknown` retains UNKNOWN with an updated diagnostic
expectation.

```text
Focused acceptance + updated regressions:
100% tests passed, 0 tests failed out of 46
Total Test time (real) =  13.09 sec

Imported regex, main:
100% tests passed, 0 tests failed out of 383
Total Test time (real) =  18.61 sec
Imported regex, change:
100% tests passed, 0 tests failed out of 383
Total Test time (real) =  21.35 sec

Odd half: 295-second controller cutoff after 3210/3487 completed.
Interrupted cases retried alone:
100% tests passed, 0 tests failed out of 6
Total Test time (real) =  20.75 sec
Remaining odd selection, including the corrected fixture lookup retry:
100% tests passed, 0 tests failed out of 272
Total Test time (real) =  22.18 sec

Even half (one temporary wrapper fixture lookup failure):
99% tests passed, 1 tests failed out of 3486
Total Test time (real) = 286.20 sec
Corrected libm_fold fixture lookup retry:
100% tests passed, 0 tests failed out of 1
Total Test time (real) =   7.06 sec
```

The union of the two selections and their continuations covers all 6,973
selected Vereda tests: 6,712 passed and 261 expected skips, with zero missing
cases and zero unresolved failures. Every new C test completed its native sanitizer
replay. Existing FUTURE/KNOWNBUG skips remain limitations rather than proofs.


## SV-Benchmarks sample

Main is commit f20356d0.

Select the first 60 tasks in sorted directory/name order among active YAML
unreach-call properties under pthread directories, excluding pthread-wmm.
Commented properties are excluded. Respect each YAML data model and run the
whole selected sample, with a 60-second kill timeout and 8 GiB address-space
cap per invocation, one verifier at a time.

| Binary | Correct TRUE | Correct FALSE | UNKNOWN | Timeouts | Compile errors | Wrong answers |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Main | 0 | 1 | 58 | 0 | 1 | 0 |
| Change | 0 | 1 | 58 | 0 | 1 | 0 |

Wrong-answer names: none. Every paired verdict is unchanged. The sole FALSE,
`pthread-barrier/unreach-reachable-capacity-input-single`, is existing sequential
barrier behavior with no spawned worker; a native sanitizer replay with argc=1
and nondeterministic top=1 confirms its assertion failure. Clang rejects the two atomic-qualified
cast comparisons in `pthread-atomic-qualifier/atomic-qual-cast`; it yields no
verification verdict and is counted separately. The other sampled programs
remain UNKNOWN, predominantly outside the initial finite scalar domain. Summed task wall times were main 9.491 s and change 9.503 s. The
sample is a local guide and provides no speed or broad benchmark-coverage claim.

The paired observations follow (T/F/U/E mean TRUE,
FALSE, UNKNOWN and compile error):

| Task | Expected | Main | Change |
| --- | --- | --- | --- |
| pthread/bigshot_s | T | U | U |
| pthread/butterfly | T | U | U |
| pthread/fib_safe-10 | T | U | U |
| pthread/fib_safe-11 | T | U | U |
| pthread/fib_safe-12 | T | U | U |
| pthread/fib_safe-5 | T | U | U |
| pthread/fib_safe-6 | T | U | U |
| pthread/fib_safe-7 | T | U | U |
| pthread/fib_unsafe-10 | F | U | U |
| pthread/fib_unsafe-11 | F | U | U |
| pthread/fib_unsafe-12 | F | U | U |
| pthread/fib_unsafe-5 | F | U | U |
| pthread/fib_unsafe-6 | F | U | U |
| pthread/fib_unsafe-7 | F | U | U |
| pthread/lazy01 | F | U | U |
| pthread/queue | F | U | U |
| pthread/queue_longer | F | U | U |
| pthread/queue_longest | F | U | U |
| pthread/queue_ok | T | U | U |
| pthread/queue_ok_longer | T | U | U |
| pthread/queue_ok_longest | T | U | U |
| pthread/reorder_2 | F | U | U |
| pthread/reorder_5 | F | U | U |
| pthread/singleton | F | U | U |
| pthread/singleton_with-uninit-problems | T | U | U |
| pthread/stack-1 | T | U | U |
| pthread/stack-2 | F | U | U |
| pthread/stack_longer-1 | F | U | U |
| pthread/stack_longer-2 | T | U | U |
| pthread/stack_longest-1 | F | U | U |
| pthread/stack_longest-2 | T | U | U |
| pthread/stateful01-1 | F | U | U |
| pthread/stateful01-2 | T | U | U |
| pthread/sync01 | T | U | U |
| pthread/triangular-1 | T | U | U |
| pthread/triangular-2 | F | U | U |
| pthread/triangular-longer-1 | T | U | U |
| pthread/triangular-longer-2 | F | U | U |
| pthread/triangular-longest-1 | T | U | U |
| pthread/triangular-longest-2 | F | U | U |
| pthread/twostage_3 | F | U | U |
| pthread-C-DAC/pthread-demo-datarace-1 | T | U | U |
| pthread-C-DAC/pthread-demo-datarace-3 | F | U | U |
| pthread-C-DAC/pthread-finding-k-matches | T | U | U |
| pthread-C-DAC/pthread-numerical-integration | T | U | U |
| pthread-atomic/dekker-unfair | T | U | U |
| pthread-atomic/dekker | T | U | U |
| pthread-atomic/lamport | T | U | U |
| pthread-atomic/peterson | T | U | U |
| pthread-atomic/read_write_lock-1 | T | U | U |
| pthread-atomic/read_write_lock-2 | F | U | U |
| pthread-atomic/szymanski | T | U | U |
| pthread-atomic/time_var_mutex | T | U | U |
| pthread-atomic-qualifier/atomic-qual-cast | T | E | E |
| pthread-barrier/unreach-reachable-capacity-arithmetic | F | U | U |
| pthread-barrier/unreach-reachable-capacity-input-function | F | U | U |
| pthread-barrier/unreach-reachable-capacity-input-scanf | F | U | U |
| pthread-barrier/unreach-reachable-capacity-input-single | F | F | F |
| pthread-barrier/unreach-reachable-capacity-input-worker | F | U | U |
| pthread-barrier/unreach-reachable-capacity-pointer | F | U | U |

Validation is for the finite SC dialect and text counterexamples. Exported
SV-COMP violation witnesses have not been independently validated. Programs
outside admission retain UNKNOWN; there is no claim of general pthread, weak
memory, race-freedom or unbounded safety support.

## CI rework decisions

Thread admission must not discard an executable violation in sequential setup.
If the finite SC construction refuses a program, an independent sequential
prefix query now starts with a fresh solver. It cuts every path at its first
spawn or unsupported pthread operation. Checks on paths without any spawn
remain eligible. The fallback can find violations but never certify safety;
explicit unwinding cuts cannot become FALSE. No constraint, deferred shared
read, or worker result from the refused SC construction survives the restart.

Unused default mutex/condition initialization may precede such a prefix. It
requires known writable, live, suitably typed storage and no overlapping
reinitialization. Initialized storage remains opaque: subsequent observations,
including library reads and atomic reads, cut the path. Unsupported TLS calls
also cut before inventing a return value. This matters because an arbitrary
`pthread_key_create` result could manufacture a failing assertion even in a
safe program. General pthread lifecycle and synchronization support is still
outside this milestone.

The CI decisions are:

| Test | Main | Submitted SC change | Reworked change | Decision |
| --- | --- | --- | --- | --- |
| esbmc/github_1583_argv_smt_symex_guard | UNKNOWN | TRUE | TRUE | CORE: the empty worker cannot change zero-initialized n. |
| esbmc/github_1583_argv_smt_symex_guard_fail | UNKNOWN | FALSE | FALSE | CORE: n remains zero, violating n == 1. |
| esbmc/github_1583_argv_sv_comp_fail | UNKNOWN | FALSE | FALSE | CORE: same joined empty worker violation. |
| esbmc/github_6413-dominance | UNKNOWN | FALSE | FALSE | CORE: the writer can precede main's assertion. |
| esbmc/github_8220_deep_switch_fail | UNKNOWN | FALSE | FALSE | CORE: alternate the two workers' reads and writes until s == 9. |
| esbmc-parallel-solving/05_pfscan-1.0_01 | FALSE | UNKNOWN | FALSE | Restore pre-spawn null argv access; retain KNOWNBUG because the imported output regex is still unmet. |
| esbmc-unix/05_pfscan-1.0_01 | FALSE | UNKNOWN | FALSE | Same program and decision. |
| esbmc-unix/00_bbuf_01 | FALSE | UNKNOWN | FALSE | Restore the unconditional assertion after sequential buffer initialization. |
| esbmc-unix/04_bzip2smp_01 | FALSE | UNKNOWN | FALSE | Restore the first option-loop assertion with argc > 1. |
| esbmc-unix/github_6831_hashing_sound | UNKNOWN | FALSE | FALSE | Re-mark FUTURE: two ordinary increments per worker can lose updates. Imported TRUE is incorrect. |
| esbmc-unix/github_6831_smt_during_symex_implied | UNKNOWN | TRUE | TRUE | Re-mark FUTURE: join guarantees x == 1, but the ESBMC diagnostic expectation is unmet. |
| esbmc-unix/github_6831_stats | UNKNOWN | FALSE | FALSE | Re-mark FUTURE: lost updates; imported TRUE is incorrect and schedule statistics are absent. |
| esbmc-unix/github_6831_stats_fail | UNKNOWN | FALSE | FALSE | Re-mark FUTURE: writer-before-checker violates the assertion, but schedule statistics are absent. |

Only MODE and recorded verdict lines change in imported tests. The broader
concurrency selection additionally recovers two pre-spawn violations:
`esbmc-unix/00_race07` accepts a zero VLA bound, and
`esbmc-unix2/01_pthread42` passes an uninitialized handle value as the output
pointer to create. Both are promoted after sanitizer confirmation. In the
latter replay, zero initialization selects the erroneous null pointer value.
TLS cases `01_pthread52`, `01_pthread53`, and `01_pthread58` remain UNKNOWN;
the prefix query cannot infer a failure from an unsupported API's return.

Native address/undefined-sanitizer replays confirm the simple cases, the
alternating deep-switch schedule, and the lost-update schedule. The lost-update
replay instruments the original program's LLVM loads/stores with mutex-protected
scheduling hooks: both workers read each old value before either writes the
next value. This exposes SC lost updates without introducing a native C race.
Bbuf and bzip2smp fail before any spawn. Pfscan's preprocessed legacy ABI cannot
be replayed with the available native sanitizer runtime; its violation follows
directly from a missing search argument (for example an option-only argument
list), which leaves argv[i] null at strlen before any create.

Five new cases cover heap/aggregate/loop setup before a violation, a violating
branch with no spawn, isolation from a failed SC encoding, unsupported TLS
results, and opaque initialized lock storage. All have native sanitizer
replays. No unsupported case is promoted to TRUE by the fallback.

Follow-up issues: none (the next step, finite thread-program semantics, stays under #49).
