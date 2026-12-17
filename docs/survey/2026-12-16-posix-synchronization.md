# POSIX condition waits, semaphores, barriers and once initialization

This implements #50 on the merged #1932, #1934 and #1935 concurrency
construction. The December 11 concurrency-verifier survey and December 16
first-milestone, finite-thread, synchronization and merge surveys informed the
change. The existing finite SC event ledger, instruction continuation guards,
read-source clocks and mutex ownership certificates remain the foundation.
There is no replacement scheduler, context bound or time-dependent verdict rule.

## State and admission

Synchronization objects have abstract state separate from their opaque bytes.
Supported storage is a resolved whole global object or live private automatic
object. The latter can be forwarded through ordinary helpers. Default static
condition and once initializers are zero; semaphores and barriers require
initialization. A private once control must be proved to contain
PTHREAD_ONCE_INIT. Every operation checks storage liveness. Earlier shared raw
accesses are audited when the abstract identity is registered; subsequent raw
accesses refuse. Dynamic initialization must precede other operations, and
reinitialization is refused. These are solver admission obligations after SC
consistency has been installed, never assumptions that erase invalid schedules.

Process-shared objects, attributes, symbolic object identities outside the
resolved domain, synchronization arrays, shared aggregate storage, heap objects,
raw representation access and unsupported operations remain UNKNOWN. Existing
property, pointer-escape, weak-memory and thread-local exclusions remain.
The independent sequential-prefix fallback now cuts at semaphore calls as well
as unsupported pthread calls, so a refused concurrent construction cannot invent
a prefix after an uninterpreted semaphore operation.

## Condition waits

The condition model checks the object, calls the existing owned-mutex release,
then calls the existing blocking reacquisition. These are separate instructions
and therefore separate ordered clocks. Other threads can acquire the mutex
between them. The return and every later instruction require the reacquisition
to complete. Stopping in between leaves the mutex released and does not complete
a join.

Any wait may wake spuriously. Consequently every finite return permitted by a
signal or broadcast is also permitted by a spurious wakeup. The projection onto
application reachability therefore needs no signal token or forced progress:
signal and broadcast validate the condition object, while each wait may attempt
to reacquire at any later scheduling point. Prefix choices also retain a waiter
that never returns. This models safety, not fairness or deadlock freedom.

Wait occurrences retain their mutex pointer and conservative start/end intervals.
A possible overlap on one condition with different mutexes refuses admission,
covering POSIX's dynamic mutex binding requirement. The interval starts before
the release and ends after reacquisition, so it can conservatively refuse some
programs rather than assume a valid binding.

Timed waits check a live private or immutable timespec and prove valid
nanoseconds. They return zero or ETIMEDOUT after reacquiring. Arbitrary elapsed
time between events permits either outcome; there is no modeled wall clock.
Invalid or unsupported deadline storage remains UNKNOWN. General aggregate
initialization is still outside the threaded memory domain; the private deadline
regressions initialize its scalar members directly.

### Review rework: unbounded predicate loops

The review's data predicate, single predicate and two-waiter broadcast loops
all leave a reachable backedge at every finite bound. A waiter may repeatedly
release and reacquire the mutex before the producer is scheduled, observing the
unchanged predicate each time. Signalling does not rule out these spurious
returns. Consequently a larger finite ledger cannot discharge coverage; neither
a signal token nor assuming eventual progress is a sound safety proof.

Wait construction now records enclosing loops, including callers through helper
functions. Loops with a SCEV constant maximum retain ordinary finite unwinding.
An open cut of any other loop containing a wait carries an explicit condition
coverage obligation. At each bound the regular solver first checks the program's
own properties with the cut in place. A satisfiable violation returns FAILED:
the cut omits later iterations and cannot invent a bounded execution. Only
after finding no violation does the solver query coverage against the complete
SC constraints. A reachable wait cut returns UNKNOWN with the reason
`unbounded condition-wait loop: spurious wakeups require a loop invariant`.
An unreachable cut permits ordinary verification. This order applies to explicit
bounds, default incremental BMC and nonincremental unrolling; the latter exposes
the obligation at the next backedge. Ordinary loop and recursion cuts retain
their bound-cut classification and continue to deepen.

The second review rework removes the earlier admission-first driver query,
which had hidden real counterexamples in the data and broadcast false twins.
All three false twins must return FAILED at bound one, while the three safe
programs retain explicit UNKNOWN without deepening. Finite timed-wait loops and
unreachable helper wait loops remain provable. There is no new bound, retry
count, fairness assumption or time-dependent switch. No spurious execution is
removed from a safety proof. Measurements for this correction are recorded in
`2026-12-16-wait-cut-counterexamples.md`.

The six reviewer programs are regression inputs, with sanitizer-native rendezvous
for the false cases instead of sleeps. A native expired timed wait replays the
allowed unprompted return; a held writer exposes the unpublished data; a barrier
between reads and writes forces the broadcast lost update. The five vacuous false
regressions now depend on actual semaphore return/count transitions, publication
after a posted semaphore or completed barrier, ETIMEDOUT, and an unchanged
predicate after an unprompted wait return. None uses an unconditional error.

## Semaphores

A process-private semaphore begins uninitialized. Initialization supplies a
nonnegative count no larger than the target's SEM_VALUE_MAX. Post increments;
a successful wait decrements a positive count; trywait returns zero on decrement
and minus one without changing a zero count. Each transition uses the same
indivisible RMW event as mutex acquisition. A blocked wait also has an enabled
read observation for initialization admission: disabling its successful RMW
must not leave that admission observation unconstrained.

Zero-count waits stop their continuation without a violation, preserving earlier
assertions and other threads. Overflow and use before initialization refuse
admission. Existing thread-local errno access remains UNKNOWN; the supported
trywait projection includes its return value and count effects. Cancellation and
signal-handler error paths are outside the admitted threaded dialect.

## Reusable barriers

Initialization supplies a positive concrete participant count. Each arrival
atomically increments an abstract ticket counter. The quotient and remainder
identify its generation and position in that generation. Arrival and return are
separate instructions: a return requires an enabled last arrival of the same
generation before its clock. The SC count chain supplies all preceding arrivals,
so every participant's pre-barrier actions precede every completed return.
A missing participant leaves each corresponding continuation blocked.

A bounded choice shared by all completed returns in one generation designates
exactly one participant for PTHREAD_BARRIER_SERIAL_THREAD. It is not fixed to the
last arriver: POSIX permits any participant. Later generations use independent
choices. Counter capacity and initialization retain explicit admission checks;
there is no modular wraparound assumption. Unsupported counts and attributes
remain UNKNOWN.

## Once initialization

A once control has unstarted, running and completed states. An entrant atomically
claims the unstarted control and runs its ordinary callback in its own thread.
The callback's completion publishes the completed state. Another entrant can
return only after observing that publication; an entrant observing running
cannot continue. The callback's memory accesses, nested calls, blocking behavior
and assertions retain their ordinary SC events and prefixes. Repeated calls do
not run another callback. Private controls use the same mechanism.

Cancellation remains excluded. An initializer reaching pthread_exit is explicitly
refused because resetting interrupted once controls is outside this model;
leaving a permanent running state would silently omit permitted retries.
The corresponding regression must remain UNKNOWN.

## Measurements and native confirmation

The original thirty-three regressions cover successful and blocked waits, trywait, dynamic and
private storage, mutex release/reacquisition, broadcast, timed and spurious
returns, reusable barriers, arbitrary unique serial returns, competing once
callers and invalid-use admission. Before this rework, the native harness compiled all 187 SC C
sources with ASan and UBSan. Safe cases exit normally and false cases reach the
error hook. Unknown cases execute a valid native branch. The spurious replay
uses a native timed release/reacquisition to force an allowed unprompted wakeup;
the once replay completes real workers in a fixed order. POSIX handshakes force
the other relevant schedules without native data races.

The original imported 386-test selection was measured with both binaries, with 60 seconds
and at most 8 GiB per verifier, using the exact registered test commands.
Only two verification verdicts change: pthread_once and
barrier_deadlock_no_check change from UNKNOWN to TRUE. Both are promoted to CORE.
The former initializes exactly once before either assertion; the latter cannot
pass its reversed barriers to reach its assertion. Each binary has 44 FALSEs;
main has 41 TRUEs and 88 UNKNOWNs, and the change has 43 TRUEs and 86 UNKNOWNs.
Both retain 212 runner entries without a verdict and one timeout. Such entries
are not proofs.

The original study also measured all 39 active unreach-call tasks in the pthread
directories that actually call these APIs, excluding declaration-only matches
and pthread-wmm.
Their declared ILP32/LP64 data models are honored. Main gives 9 TRUE, 6 FALSE and
24 UNKNOWN. The change gives 16 TRUE, 10 FALSE, 9 UNKNOWN and 4 timeouts.
There are no wrong answers. Seven new TRUEs are barrier coverage/blocking cases.
The four new FALSEs are capacity-arithmetic, capacity-pointer, four-party-wait
and two-waiters. The native harness also compiles these exact benchmark sources
with sanitizers, chooses top=1, and uses their real barriers to force every
participant through to the error hook. All four replay successfully.

A review found two problems: the usual `while (!ready) pthread_cond_wait(...)`
loop deepened without end on safe programs, and five false tests failed
unconditionally. The false tests now assert real conditions. A reachable wait
loop now ends at the first bound: Vereda first checks for violations, so real
counterexamples are kept, then answers UNKNOWN when only the wait-loop cut
remains (see 2026-12-16-wait-cut-counterexamples.md). Native replay agrees with
every SC source, the imported concurrency tests keep their results, and the full
suite passes.

Follow-up issues: none
