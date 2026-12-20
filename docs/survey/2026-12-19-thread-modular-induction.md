# Thread-modular sequential induction

Threaded no-overflow and valid-memsafety tasks previously had no sequential
induction opportunity. The new proof-only reduction uses the existing PointsTo
analysis and ordinary sequential verification pipeline.

A copy of main retains initialization and replaces each dynamic create with a
nondeterministic choice: execute its worker with the actual argument and return
from main, or continue checking main. Checking every choice checks every worker
instance, as well as main's continuation. This also covers repeated spawns from
a loop without enumerating a population. The original threaded module remains
available for counterexamples and for inconclusive abstraction checks.

Writes potentially reachable after a create in main, and writes in workers and
helpers, contribute may-target objects to the interference set. Stack accesses are private only when rooted directly in the current
invocation's own alloca. PointsTo's opaque-escape flag alone does not establish
thread privacy. Indirect stack accesses, including standalone retained access
checks and lifetime markers, refuse the reduction. Reads of affected objects return fresh
values of the original scalar type. The load itself remains volatile, preserving
its memory-validity checks. Atomic read-modify-write accesses retain their side
effects and validity checks but their observed values become nondeterministic.
Object granularity and including a thread's own writes deliberately lose
precision. There are no lock-based assumptions. Waiting at supported global
mutexes and joins is removed; return codes become nondeterministic. A create
still writes a nondeterministic handle through its original destination. Handle
destinations and opaque mutex storage also enter the interference set: removing
calls must not lose their implicit writes. Reads of opaque mutex storage are
havocked even before spawning, since the erased calls may already have changed
it during initialization. Program stores, atomic updates and handle writes to
mutex storage refuse the reduction; the normal-mutex storage certificate must
remain valid throughout execution.

For every concrete interleaving, choose the worker instance being checked (or
main), the same main prefix, arguments and private choices, and the concrete
value at each affected read. These values are among the independent choices of
the abstraction. Unaffected cells retain their initial or sequential values:
PointsTo supplies complete may-target sets, and every possible concurrent writer
is included. Removing waits permits additional paths. Shared pointer publication,
escaped stack storage, freeing/reallocation, unknown effects, unsupported atomics
and memory intrinsics refuse the reduction instead of assuming independence.
Pointer-bearing cells also reject interference through type-punned integer stores.
Calls back into the entry function also refuse the reduction: its initialization
prefix must execute only in the initial thread. TLS, thread-identity intrinsics,
module assembly, implicit global constructors and
destructors, and unrecognized library models refuse the reduction. Scalar nondet
builtins must take no arguments; memory-havoc builtins are not pure observations.
Generated observations always use fresh declarations, including when a user has
defined a function with the requested name. Regression cases cover both name
collisions and reentering main after a spawn.
This preserves the addresses and lifetimes used by the simulation. Therefore a
property proved on all abstract paths holds for each concrete thread, hence for
every interleaving. An abstract counterexample has no corresponding guarantee.

Only no-overflow and valid-memsafety select this reduction. Heap allocation
refuses the memory-safety reduction: valid-memsafety includes memtrack, and loss
of the last root can depend on combined thread actions. Static-storage memory
safety has no such heap tracking obligation. Explicit leak checking, property tables and dump modes keep their existing paths.
A successful reduction emits the ordinary correctness witness from the original
module; the child never writes a witness. Unreach-call is not
selected in this first version.

The driver isolates the proof in a child process before solver threads exist.
The child runs one complete base/inductive-step opportunity at k=1 and suppresses
its own verdict output. Only a successful proof is accepted by the parent. All
other exits resume the unchanged threaded search. The bound is a fixed proof
attempt, not a time-based choice, and supplies no bounded-success shortcut.
The child inherits CPU affinity and address-space limits and dies with its parent.

Regression cases cover guarded scalar arithmetic, initialized array bounds,
a genuine overflow, an invalid read, errors in a second worker and main, and a
spurious abstract overflow that must
fall back to complete threaded unwinding. A joined writer/reader regression
also checks that a main-local object passed to threads cannot be mistaken for
private storage: worker effects must survive joins. Native ASan/UBSan executions agree
with their expectations, with LeakSanitizer disabled for sandbox compatibility.

The complete 60-row sample produced 11 new modular TRUE answers (seven
no-overflow, four valid-memsafety), at k=1 in 0.185-0.383 seconds including the
frontend. Two further TRUE answers and one FALSE answer came from the existing
threaded search, so those timing-sensitive differences from the supplied baseline
are not attributed to the reduction. No definitive verdict disagreed with its
YAML expectation. The baseline gave 58 timeouts and two unknowns; after gave
13 TRUE, one FALSE, 43 timeouts and three unknowns. One unknown exhausted the
address-space limit. The new regression suite passed all 11 configurations;
all 141 related tests passed. Both requested label shards hit their 295-second
caps: 2719/4443 and 2418/4442 completed, with no failures reported. Their remaining
3748 configurations were not verified within those caps.

<!-- benchmark comparison -->
## Benchmark comparison

Sample completed: before 60/60, after 60/60; new TRUE answers 13; thread-modular gains 11; wrong definitive verdicts 0.

Each row uses its YAML input, data model, and selected property file, with --k-induction, a 120-second wall limit and an 8 GiB address-space cap. This is a 60-row family-stratified sample including the six property rows of all three named tasks (48 expected TRUE rows and 12 expected FALSE rows). Baseline: the supplied main binary 937d3a707, with its models beside it. Times include frontend compilation and are local guides under shared-machine load. A TRUE without the modular marker comes from the existing threaded search; such a timing-sensitive gain is not attributed to the new mechanism.

| Task | Property | Expected | Before | Seconds | After | Seconds | Method |
|---|---|---|---|---:|---|---:|---|
| goblint-regression/28-race_reach_02-simple_racefree.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| goblint-regression/28-race_reach_02-simple_racefree.yml | valid-memsafety | true | TIMEOUT | 120.01 | TRUE | 0.27 | thread-modular |
| pthread-ext/09_fmaxsym.yml | valid-memsafety | true | TIMEOUT | 120.02 | TRUE | 0.38 | thread-modular |
| pthread-ext/09_fmaxsym.yml | no-overflow | true | TIMEOUT | 120.02 | TRUE | 0.28 | thread-modular |
| weaver/popl20-min-max-inc.wvr.yml | valid-memsafety | true | TIMEOUT | 120.03 | TIMEOUT | 120.01 |  |
| weaver/popl20-min-max-inc.wvr.yml | no-overflow | true | TIMEOUT | 120.01 | TRUE | 0.23 | thread-modular |
| goblint-regression/04-mutex_36-trylock_nr.yml | valid-memsafety | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| ldv-races/race-4_1-thread_local_vars.yml | valid-memsafety | true | TIMEOUT | 120.02 | TIMEOUT | 120.01 |  |
| pthread/fib_safe-10.yml | no-overflow | true | TIMEOUT | 120.02 | TIMEOUT | 120.02 |  |
| pthread-complex/safestack_relacy.yml | no-overflow | true | TIMEOUT | 120.02 | UNKNOWN | 92.65 |  |
| pthread-deep-loop/jobqueue-offbyone.yml | valid-memsafety | false | TIMEOUT | 120.01 | TIMEOUT | 120.02 |  |
| pthread-driver-races/char_generic_nvram_nvram_unlocked_ioctl_write_nvram.yml | no-overflow | true | TIMEOUT | 120.02 | TIMEOUT | 120.01 |  |
| pthread-ext/02_inc_cas.yml | valid-memsafety | true | TIMEOUT | 120.02 | TIMEOUT | 120.01 |  |
| pthread-lit-mutants/sssc12_variant-v1.yml | valid-memsafety | false | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-memsafety/list1_pass-by-ref_true.yml | valid-memsafety | true | TIMEOUT | 120.02 | TIMEOUT | 120.02 |  |
| pthread-overflow/barrier-reuse-no-reset.yml | no-overflow | false | TIMEOUT | 120.01 | TIMEOUT | 120.02 |  |
| pthread-protocols/invariant-clamped-sum.yml | no-overflow | true | TIMEOUT | 120.02 | TIMEOUT | 120.01 |  |
| pthread-theta/exponential-nondet.yml | no-overflow | true | TIMEOUT | 120.01 | TRUE | 0.21 | thread-modular |
| pthread-thread-pool/byte-counter.yml | no-overflow | false | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| weaver/array-eq-symm.wvr.yml | no-overflow | true | TIMEOUT | 120.03 | TIMEOUT | 120.01 |  |
| goblint-regression/04-mutex_42-trylock_2mutex.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread/fib_safe-11.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-complex/workstealqueue_mutex-2.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-driver-races/char_generic_nvram_read_nvram_nvram_unlocked_ioctl.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-ext/04_incdec_cas.yml | valid-memsafety | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-overflow/deep-fib-mutex.yml | no-overflow | false | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-protocols/ratelimit-shared-budget.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-theta/unwind1-nondet.yml | no-overflow | true | TIMEOUT | 120.01 | TRUE | 0.23 | thread-modular |
| pthread-thread-pool/slot-table.yml | valid-memsafety | false | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| weaver/array-eq-trans.wvr.yml | no-overflow | true | TIMEOUT | 120.03 | TIMEOUT | 120.01 |  |
| goblint-regression/09-regions_17-arrayloop_nr.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread/fib_safe-6.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-complex/workstealqueue_mutex-2.yml | valid-memsafety | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-driver-races/char_generic_nvram_read_nvram_write_nvram.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-ext/08_rand_cas.yml | valid-memsafety | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-overflow/nthreads-join-results.yml | no-overflow | false | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-theta/unwind2-nondet.yml | no-overflow | true | TIMEOUT | 120.01 | TRUE | 0.26 | thread-modular |
| weaver/chl-name-comparator-subst.wvr.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| goblint-regression/09-regions_17-arrayloop_nr.yml | valid-memsafety | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread/fib_safe-7.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-driver-races/char_pc8736x_gpio_pc8736x_gpio_get_pc8736x_gpio_set-set_ovfl.yml | no-overflow | false | UNKNOWN | 2.25 | UNKNOWN | 2.19 |  |
| pthread-ext/09_fmaxsym-zero.yml | no-overflow | true | TIMEOUT | 120.01 | TRUE | 0.23 | thread-modular |
| pthread-overflow/nthreads-product.yml | no-overflow | false | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| weaver/chl-name-comparator-subst.wvr.yml | valid-memsafety | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| goblint-regression/13-privatized_04-priv_multi_true.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread/fib_unsafe-10.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| pthread-ext/09_fmaxsym-zero.yml | valid-memsafety | true | TIMEOUT | 120.01 | TRUE | 0.19 | thread-modular |
| pthread-overflow/nthreads-spawn-chain.yml | no-overflow | false | TIMEOUT | 120.01 | FALSE | 118.39 |  |
| weaver/chl-name-comparator-symm.wvr.yml | valid-memsafety | true | TIMEOUT | 120.01 | TRUE | 97.22 | threaded search |
| goblint-regression/13-privatized_52-refine-protected-loop2-small_true.yml | no-overflow | true | TIMEOUT | 120.02 | TIMEOUT | 120.01 |  |
| pthread/fib_unsafe-11.yml | no-overflow | true | TIMEOUT | 120.02 | TIMEOUT | 120.01 |  |
| pthread-ext/11_fmaxsymopt-zero.yml | no-overflow | true | TIMEOUT | 120.01 | TRUE | 0.18 | thread-modular |
| pthread-overflow/nthreads-unbounded-spawn.yml | no-overflow | false | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| weaver/chl-name-comparator-trans.wvr.yml | no-overflow | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| goblint-regression/13-privatized_68-pfscan_protected_loop_minimal_interval_true.yml | no-overflow | true | TIMEOUT | 120.02 | TIMEOUT | 120.01 |  |
| pthread/fib_unsafe-6.yml | no-overflow | true | TIMEOUT | 120.02 | TRUE | 110.62 | threaded search |
| pthread-ext/11_fmaxsymopt-zero.yml | valid-memsafety | true | TIMEOUT | 120.02 | TRUE | 0.20 | thread-modular |
| pthread-overflow/order-missing-join.yml | no-overflow | false | UNKNOWN | 0.61 | UNKNOWN | 0.55 |  |
| weaver/chl-name-comparator-trans.wvr.yml | valid-memsafety | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |
| goblint-regression/13-privatized_68-pfscan_protected_loop_minimal_interval_true.yml | valid-memsafety | true | TIMEOUT | 120.01 | TIMEOUT | 120.01 |  |

Follow-up issues: heap interference and lifetime proofs, including a compositional memtrack rule.
