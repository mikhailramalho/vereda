# No-trace loops become awaits

Issue #1968 shape 1 admits a static certificate over rolled loop IR. Loops
must have no child loops, their only exit must be at the header, and every
header phi must receive itself on every back edge. Direct integer-global
loads require matching types and integer-constant initializers, excluding
padding and uninitialized reads. Comparisons, casts, freezes and branches
are admitted. Shared writes, changing carried locals and assertion bodies
retain their previous behavior.

A read-only loop keeps its first header visit and all exits, then discards
its failed continuation. Sequential safety therefore sees assume(condition);
sequential termination records a nontermination claim on the failed path.
Threaded execution retains the scheduling choices of its reads and permits
the thread to remain blocked without a deadlock claim.

Synchronization loops additionally admit one direct condition wait or an
unlock followed by a lock on the same global mutex in a single body block.
One representative release/reacquire and the following header test remain.
The failed continuation is discarded. Any finite environment prefix needed
before a successful test can execute while the mutex is released. The first
visit retains synchronization validity checks, and the matched pair restores
entry ownership. Return values must be unused; other calls are refused.

CAS loops require a direct integer global and a header branch on the CAS
success bit, with success exiting and failure taking the back edge. Failed
CAS writes nothing; the retained successful exit keeps the actual atomic
update. Other RMW operations and branches that can repeat after success are
refused. Admission uses no invariant, unrolling search, iteration cap or
solver-dependent heuristic. Unsupported shapes keep existing coverage cuts.

Regression twins cover sequential safety and termination, atomic flag spins,
condition waits with broadcast and shared data, unlock/lock polling, and CAS
retry. The unlock twins explicitly initialize their mutex before spawning
threads. The no_trace twins run in both pointer widths; the six sc_posix_review
condition twins retain their original POSIX static initializers and run at
the default -m64 only. Native sanitizer runs use forced
rendezvous where a violating schedule is needed; false assertion twins exit
through reach_error, safe concurrent twins terminate normally, and intended
infinite executions remain blocked. Refusal tests retain coverage failures,
which are not native safety violations. The recursive termination regression
now correctly reports a nonterminating read-only suffix after its finite
recursive prefix.

Static mutex initializers at -m32 lose the pthread_mutex_t type and are
refused, so the condition-wait twins run at -m64 only.

Sequential synchronization loops now share the read-only loop nontermination
claim when checking termination without threads. After the representative
release/reacquire, only the failed header-test continuation guards that claim;
a successful exit does not trigger it. New unlock/lock false and safe twins
and a sequential condition-wait false twin cover both -m32 and -m64. Both
false programs remain blocked in native -m64 runs with a two-second timeout;
native -m32 execution is unavailable here (the processes receive SIGSYS).
The rebuilt no_trace, sc_, termination and kinduction selection completed
with 2,337 passing tests, 220 skipped tests and no failures.

Follow-up issues: #1977
