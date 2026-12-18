# Thread-local globals in SC executions

For #2154 the IR loader replaces llvm.threadlocal.address with its global
operand in threaded programs as well. Each worker already starts with its
own copy of the initialized memory state. A thread-local global uses the
same object number in each copy, so the walker must first establish that
its address stays private. Undefined or externally initialized thread-local
storage and addresses that may escape refuse the encoding.

The capture check follows addresses into helpers. It ignores the address
operand of volatile and atomic accesses, while still checking the value
being stored. The private memory path keeps these accesses out of the SC
memory events. A pointer stored in a thread-local slot can still point to
shared memory, and the ordinary shared access checks apply to its pointee.

Pthread key destructors run in the exiting thread. When both features are
in use, the walker merges the private states at normal returns and
pthread_exit and carries the resulting state through the cleanup callbacks.

The assertion pair replayed with ASan and UBSan at both widths with exits
0 and 42. The atomic case exited 0 at both widths. The race check reports
a race on a shared integer reached through thread-local pointers.

The ten listed ILP32 runs used incremental BMC with 25 seconds per property.
The escaping address in thread-local-value-race gave UNKNOWN as required.
The other nine entered SC exploration and reached the time limit. Arraylock
reached bound 3, thread-local-value-dynamic reached 15, and thread-local-value
and thread-local-value-cond reached 31.

At process exit, memtrack also needs the terminating thread's private TLS
pointer slots. The shared event ledger has no writes to those slots. Save
their values with the exit guard when main returns or a thread calls exit.
A completed worker's TLS has expired and contributes no roots. Native
LeakSanitizer reported no leak for the main return and exit cases, and
a four-byte leak for both an overwritten slot and an exited worker's slot.
The four tests agreed at both pointer widths.
