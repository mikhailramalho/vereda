# What stopped the thread encoding before the sequential fallback?

The sequential nightly 49973052952 (47e6c214) had 59 task and property
pairs with the five fallback messages in #2123. The parallel nightly
49973056630 had the same pairs. Count each pair once. The separate
54-row sample of outstanding results from the iekke comparison contained
none of those messages.

I reran all 59 pairs with the #2122 diagnostics (777c86ef5), incremental
BMC and k-induction, using each task's data model and property with a
60-second wall limit. The logs show 36 thread refusals, seven answers
matching the expected verdict (five true and two false), and 16 timeouts.
No timed-out run reported a thread refusal before the cutoff.

## The 36 refusals

| Earlier fallback | Pairs | First thread refusal | Where to track it |
| --- | ---: | --- | --- |
| Opaque pthread storage passed to `list_add` | 25 | Unresolved mutex object | #2117 |
| Unsupported `pthread_mutex_init` | 4 | Unmodelled threaded call to `fwrite` | #2072 |
| Unsupported `pthread_mutex_init` | 3 | Excluded `pthread_attr_init` | #2130 |
| Unsupported `pthread_mutex_init` | 3 | Unresolved mutex object | #2131 |
| Unsupported `pthread_mutex_init` | 1 | Mutex outside the initialized scalar domain | #2121 |

All ten Goblint tasks (09-regions 21, 22 and 24 and 28-race_reach
90 through 93 including variants) initialize `c.slots_mutex[i]` in a
global aggregate. Resolving those array elements is the first obstacle.
The list helper appears only when the sequential prefix runs.

In `pthread/twostage_3` and `twostage_3-2` the threaded walk encounters
`fwrite` for diagnostic output. These programs also allocate locks on the
heap. In `pthread-C-DAC/pthread-numerical-integration`, line 1384 initializes
the thread creation attributes later passed to `pthread_create`. Mutex
attributes (#2119) are a separate API. In `pthread-overflow/torn-two-locks`
both locks are fields of a heap allocation.

### Indirect publication of stack storage

In `pthread-complex/bounded_buffer`, workers receive records containing
a pointer to the stack buffer with the mutex. Two other publication paths
in the separate 54-row rerun help explain this refusal.

* `pthread-divine/one_time_barrier_twice_2t` passes a record containing
  pointers to two local barriers. It also fails mutex identity resolution.
* Both `ldv-races/race-3_2-container_of-global` and its `3_2b` variant
  publish an interior pointer to a local record through a global. They
  pass null to the callbacks and fail the live mutex storage check.

The walk in `findSharedLocals` starts from the fourth argument of
`pthread_create`. It follows pointer producers and function arguments
but misses the stores that publish these other objects. Consequently
`newLocal` skips `collectMutexFields` for the containing allocations.
The common work in #2131 is to discover these objects while preserving
lifetime and field checks. Further refusals may surface after admission.

## The other 23 pairs

| Earlier fallback | Correct | Timed out |
| --- | ---: | ---: |
| Unsupported `pthread_mutex_destroy` | 6 | 2 |
| Unsupported `pthread_mutex_lock` | 0 | 1 |
| Verifier atomic marker or missing body | 1 | 13 |

The three LDV `race-1_{1,2,3}-join` cases all passed memory safety.
Only the first passed reachability, with expected violations in the other
two. Both properties timed out for `race-4_1-thread_local_vars`.
The lock row was `pthread-overflow/nthreads-unbounded-spawn` on overflow.

For the atomic marker group, `pthread-ext/48_ticket_lock_low_contention_vs`
passed overflow and timed out on memory safety. All twelve overflow
checks on `pthread/fib_safe` and `fib_unsafe` (5 through 7 and 10 through
12) timed out. These timings alone give no evidence of an unsupported
atomic operation.

Follow-up issues: none
