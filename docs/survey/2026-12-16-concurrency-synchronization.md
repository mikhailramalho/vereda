# Finite SC synchronization for #49

The recommendation and ordered milestones in the December 11 concurrency
survey, and the December 16 first-milestone report, define the starting point.
This change implements synchronization from later-work item 3, retaining the
walker's guarded finite-event construction and per-read source clocks. Thread
creation, joins, loops and recursion retain the first milestone's admission
rules. There is no round, context-switch or schedule bound.

## Domain and ownership

Default pthread mutexes support lock, unlock, trylock and null-attribute dynamic
initialization. Static storage uses the target's all-zero default mutex
representation. Private automatic mutex storage supports dynamic initialization;
its preparatory local stores are opaque and never supply synchronization state.
Initialization returns zero in this verification dialect, as supported thread
creation does. Resource-exhaustion failures are outside that dialect.

A mutex identity has separate abstract state: uninitialized, free, or owned by
a particular thread. Static default mutexes start free; private dynamic storage
starts uninitialized. Acquire reads the previous state and writes ownership only
when free. Only a completing acquisition is a synchronization event; its guard
includes the free-state predicate. Otherwise the continuation stops before
completion. Trylock observes the actual state and continues with Linux EBUSY
(16), or zero when it acquires. Unlock requires the calling thread's ownership.

An initialization must precede every other operation on that mutex. Program
order and create edges discharge cases that are statically ordered after it.
Remaining pairs contribute an admission predicate. A per-thread Boolean
certificate records successful acquisitions and removes released guards.
An unlock is certified only after proving that its guard implies this local
held predicate. Initialization and certified releases need only write free
state. The first invalid release cannot have such a certificate: a preceding
successful acquisition without a local release still owns the lock, unless an
earlier invalid release occurred. This induction discharges ownership without
assuming other threads' correctness. Conditional and repeated invalid releases
retain explicit regressions.

Uncertified ownership, use before initialization, and unordered initialization
retain full state predicates. After the SC constraints are installed, any
satisfiable or unknown admission query refuses the construction. Invalid
operations are never silently assumed away to obtain TRUE. Local storage must be proved live under
the actual continuation guard; allocation liveness itself depends on that guard.
Raw observations or subsequent mutations of initialized mutex bytes refuse.

Concrete mutex addresses resolve to whole global or private automatic objects.
A finite symbolic identity can choose among default initialized global mutexes.
The walker first proves, without unfinished SC read constraints, that the pointer
belongs to this domain. Each candidate then receives a pointer-equality guard.
Offsets, attributes, non-default representations, heap mutexes and pointers whose
domain cannot be proved retain UNKNOWN. Mutex arrays and general shared memory
remain outside the first milestone's scalar domain.

## Atomic transitions and regions

The event ledger now represents an indivisible read-modify-write: an observed
value and a written value share one clock. The read source strictly precedes
that clock; the event cannot source its own observation. The last-write rule
includes every other preceding write or RMW. This gives an RMW exactly the state
immediately preceding its write, without an intervening access. Failed CAS and
busy trylock use state-preserving writes, equivalent to reads for the
reachability property. Weak CAS also retains the existing spurious-failure
choice. Integer and floating-point operation evaluation reuses the encoder.

LLVM load, store, RMW and cmpxchg require system-scope seq_cst ordering; cmpxchg
requires it on both success and failure. Other orderings, narrower scopes and
fences retain UNKNOWN. Pre-optimization exclusion markers preserve even unused
unsupported atomic operations. Ordinary shared accesses still belong to the
explicit SC dialect; this is not a C11 data-race-freedom claim.

Verifier atomic functions receive begin/end calls before optimization, including
an end on each return, including atomic functions used directly as worker
entries. Marker names remain builtins when the input supplies empty native
stubs: their bodies and purity attributes cannot erase synchronization during
optimization. Atomic function memory/synchronization attributes and call-site
attributes are also made consistent with the injected lock effects. Marker
calls carrying noreturn/returns-twice assumptions retain exclusion markers,
because source successors may already have been removed. Explicit markers and
these wrappers share one global lock. Every instruction has a scheduling gate that permits free state or this
thread's ownership. The gate projects that predicate directly onto possible
latest sources rather than introducing unused data bits. Instructions and their
synthetic synchronization observations share a clock; successive instruction
clocks remain strictly ordered. Programs without verifier atomic regions need
no global-lock gates.

Nesting uses occurrence tokens that save the preceding lock state; an end
restores the matching begin's preceding state. For programs whose functions all
have structurally balanced markers, CFG depth analysis proves that each helper
preserves its caller's depth. Adding the depths at suspended call sites gives
an exact nesting depth at each marker. Nested markers then need no ownership
transition: their instruction, continuation and scheduling gate remain. This
removes redundant reentrant transitions without collapsing critical sections or
removing failing prefixes. Programs lacking that structural proof retain token
transitions and solver admission checks for invalid ends and unbalanced returns.

## Prefixes, completeness and traces

The continuation after a successful mutex operation includes its state predicate.
A blocked acquisition therefore cannot execute later instructions or complete a
join. Its earlier prefix remains available to every safety query. A stopped
atomic region similarly retains the global lock: it need not complete or release
the lock for an earlier internal assertion to fail. Other threads cannot observe
its intermediate state after that stop. No fairness, race or deadlock property
is inferred.

Enabled clock order, last-write constraints and ownership transitions give an
SC execution of the admitted prefixes. Conversely, any finite execution gives
those clocks, sources and ownership states. Pure local instructions can retain
the first milestone's disabled-event placements. A proof still requires every
thread, branch and loop to be covered; reached loops remain UNKNOWN in this
step. A refused construction retains the independent pre-spawn FALSE fallback,
which can never certify TRUE. That fallback cuts at verifier atomic constructs
as well as unsupported pthread calls; it cannot invent a violation after an
unmatched marker. Counterexamples keep the existing clock ordering
and thread names on every printed state.

## Validation

Nineteen safe/false pairs cover static and dynamic mutexes, finite symbolic
aliases, private mutex storage, free/busy trylock, blocked prefixes, named atomic
functions and worker entries, explicit/nested/stopped regions, native marker
stubs, SC loads/stores, RMW and CAS. Eight admission cases cover invalid
ownership and reinitialization, conditional/double releases, malformed atomic
prefixes and weaker orderings. Four former synchronization exclusions now prove
TRUE. The 32-bit private dynamic mutex safe/false cases also give TRUE/FALSE in
isolated verification runs.

Every SC C file is compiled natively with address/undefined sanitizers. The
native ctest runs 91 SC C files plus one imported forced-schedule replay: 92
checks, all passing. FALSE cases use forced schedules and reach the error hook;
UNKNOWN admission tests choose a valid native branch/sibling rather than replay
POSIX undefined behavior. Leak detection remains disabled as in the existing
harness. The native suite timeout is enlarged for CI; its scripts use subprocess
timeouts and the compiler passed by CMake.

The complete imported verdict-change list relative to main is:

| Test | HEAD | Change | Native confirmation |
| --- | --- | --- | --- |
| esbmc-unix/github_9441_atomic_narrow_rmw_fail | UNKNOWN | FALSE | Both workers read zero before either atomic store, leaving c == 1. |

Only MODE and recorded verdict lines change in that imported source. The native
replay instruments its LLVM read sites with a barrier while retaining the
original callback body. It is promoted to CORE. The 386-test selection otherwise
retains its existing runner ERROR and unsupported-builtin entries, which are not
verification results.

The new unmatched-end prefix regression exposes a baseline policy bug: HEAD
reports FALSE after an unsupported atomic marker in the independent sequential
fallback. The change correctly answers UNKNOWN. No current wrong verdict was
found.

The same 60 active YAML pthread tasks as the first-milestone survey were run with
their declared data models, a 60-second kill timeout, and an 8 GiB cap per
invocation.

| Binary | Correct TRUE | Correct FALSE | UNKNOWN | Timeouts | Compile errors | Wrong answers |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Main | 0 | 1 | 58 | 0 | 1 | 0 |
| Change | 2 | 3 | 54 | 0 | 1 | 0 |

The four new answers are butterfly (TRUE), lazy01 (FALSE), stateful01-1 (FALSE),
and stateful01-2 (TRUE). Forced native sequential-worker schedules confirm both
new failures and the stateful safe sibling with sanitizers. Butterfly is the
finite six-thread seq_cst coherence example. Atomic-qual-cast still fails
compilation, and the existing sequential barrier FALSE is unchanged. Wrong-answer
names: none. Summed task times were 10.260 seconds for main and 42.768 seconds for
the change; these local measurements are guides, not a broad performance claim.

Focused and imported ctest summaries:

~~~text
108 focused checks, including native replay:
100% tests passed, 0 tests failed out of 108
Total Test time (real) =  27.73 sec

Imported selection, main:
100% tests passed, 0 tests failed out of 386
Total Test time (real) =  18.85 sec
Imported selection, change:
100% tests passed, 0 tests failed out of 386
Total Test time (real) =  25.14 sec
~~~

The full Vereda suite passes on the change.

Follow-up issues: none
