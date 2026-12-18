# Default thread creation attributes (#2130)

The three pthread-C-DAC/pthread-numerical-integration properties
(unreach-call, valid-memsafety and no-overflow, ILP32) all reproduce the
excluded pthread_attr_init at line 1384 on ce445bb60. Measurements use the
BenchExec incremental BMC and k-induction options and a 60-second wall limit.
Before: UNKNOWN in 0.26, 0.18 and 0.18 seconds respectively. After admission,
all three remain UNKNOWN, now at aliased pthread handles, in 0.27, 0.23 and
0.20 seconds. These are local wall times including compilation, with other jobs
running; no timeout occurred. Attribute admission exposes a different
identity limitation rather than proving these benchmarks.

The threaded walker uses an SC synthetic state per resolved pthread_attr_t
object: dead before initialization and after destruction, live with defaults
otherwise. Creation reads that state and does not transfer the attribute object
to the worker. Guarded operations participate in lifetime admission, so a
possible invalid lifetime yields UNKNOWN. Existing object admission checks
storage extent, lifetime, family identity, and raw accesses. Unresolved,
overlapping and copied identities remain conservative.

JOINABLE, SYSTEM scope and INHERIT_SCHED setters are accepted only when their
values are proved to equal the Linux defaults. Scheduling setters, DETACHED,
explicit stacks and other unsupported operations remain refused. The default
stack size depends on the execution environment: one symbolic default size
per walk supports getstacksize followed by a setter proved to restore that
same size. It is bounded below by Linux PTHREAD_STACK_MIN (16384); a numeric
size with no proof of equality remains unsupported. No host-specific default
stack size is assumed. Attribute initialization and destruction return zero,
as do the existing admitted pthread operations.

Regression coverage includes safe creation and join, destruction after create,
destroy/reinitialize, default setters, a reachable error, default stack-size
round trip, changed size and scheduling refusal, and IR cases for destroyed,
uninitialized, different, detached and overlapping output attribute objects. IR lifetime cases avoid
executing undefined C behavior natively. The five new C programs were compiled
and executed with AddressSanitizer and UBSan: four exit normally and the
intentional error aborts. LeakSanitizer was disabled, as it could not trace the
process there. The final targeted eleven-test group passes (including the
pre-existing getter regression). The overlap regression checks that the getter
cannot overwrite opaque attribute state.

Both ctest halves were run with 16 workers and a 295-second wall
limit. They reached that limit after 1774/3976 and 1447/3975 completed tests;
each had three individual test timeouts and no ordinary failures. These partial
runs do not establish a full-suite pass. All eleven targeted tests passed.

Follow-up issues: none
