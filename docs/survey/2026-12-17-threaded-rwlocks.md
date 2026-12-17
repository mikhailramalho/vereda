# Read-write locks in threaded programs

For #2072, read-write locks were one of the refusals left among the 46
ReachSafety-Concurrency tasks that ESBMC solves and an older nightly
left UNKNOWN. The front end marked every `pthread_rwlock_*` call as an
excluded operation, so 18_read_write_lock lost the thread encoding.

## Model

`pthread_rwlock_rdlock`, `pthread_rwlock_wrlock` and
`pthread_rwlock_unlock` on a global with the default static initializer
are now transitions on one SC state, as for mutexes. The state is 0 when
free, the reader count while read locked, and 2^32 plus the owner while
write locked. A writer acquires only a free lock, and a reader acquires
one with no writer. Only successful acquisitions are events, so a
blocked thread ends its prefix. POSIX leaves unspecified whether a
reader waits for a blocked writer, and readers here wait only for a
holder, which keeps both behaviours.

Each thread keeps a local certificate for the read and write locks it
holds. An unlock must prove, on its own path, that the thread holds one
of them, and otherwise the encoding is refused. Locking again while the
thread may hold the lock fails admission. This is undefined for a
writer, and a reader would need a per-thread count. Initialization,
destruction, the try and timed variants, and locks in automatic or heap
storage stay excluded. Raw accesses to the lock's storage fail admission
like those to other synchronization objects. The data race check gets no
lock-set shortcut for read-write locks. It uses the full SC query, which
is slower but stays sound when two readers write.

## Result

At 60 seconds on the 46 tasks, main against this change:

| Task | Expected | Main | This change |
| --- | --- | --- | --- |
| 18_read_write_lock | true | UNKNOWN | true, 0.02 s |

No other verdict among the 46 changed. Other tasks that call the same
functions, at 60 seconds, all UNKNOWN on main:

| Task | Property | Expected | This change |
| --- | --- | --- | --- |
| 04-mutex_41-pt_rwlock | no-data-race | true | true |
| 04-mutex_54-pt_rwlock_ww | no-data-race | true | true |
| 04-mutex_55-pt_rwlock_rr | no-data-race | false | false |
| lost-update-under-rdlock-race | no-data-race | false | false |
| 04-mutex_41-pt_rwlock | no-overflow | true | true |
| 04-mutex_54-pt_rwlock_ww | no-overflow | true | true |
| lost-update-under-rdlock | no-overflow | false | false |

As a further check, 18_read_write_lock with the writer taking a read lock
instead now fails.

Follow-up issues: none
