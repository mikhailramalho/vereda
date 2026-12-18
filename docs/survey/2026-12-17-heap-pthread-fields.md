# Mutexes and condition variables in shared records

The five cases in #2121 initialize mutex fields in globals. Their
sequential-prefix diagnostic described unsupported initialization
storage. The threaded walk had rejected the enclosing aggregate as a
scalar mutex. Global mutex subobject resolution already addresses that
refusal. The separate per-thread-array-join-counter-race case allocates
a mutex array with a symbolic element count.

The walker now identifies an explicitly initialized condition field by
its address within a global, shared stack record or heap allocation.
A typed initialization preserves its extent and ABI alignment through
IR preparation, so a heap mutex or condition field can use the same
byte-range audit as a declared field. A checked allocation may still
contain a null alternative. The walker resolves it only when the call
guard proves a unique heap address. Each operation must occur after
allocation and before release, with the entire field in bounds. Sorting
the ranges exposes overlapping fields, and ordinary accesses must stay
outside them. Adjacent data remains available to the memory model.

With a 60 second limit, 05-lval_ls_04-fld_nr returned TRUE for overflow
safety in 0.18 seconds. The race check for workstealqueue_mutex-1 and
the overflow, reachability and memory safety checks for
workstealqueue_mutex-2 timed out walking bound three. All five results
match the global mutex change alone. The race check for
per-thread-array-join-counter-race remained UNKNOWN in 0.27 seconds.
Its mutex pointer could not be proved to lie in the known set. Heap
initialization without a typed extent also remains unsupported.

The regression pairs exercise a heap record shared by two threads and
condition fields in a global and a shared stack record. Native replay
with ASan and UBSan at both widths returned 0 on the safe programs and
42 on the failing twins. The verifier agreed in all eight runs.
Separate probes with undersized storage, a cast into another field and
a raw byte store into the mutex all returned UNKNOWN.

Follow-up issues: #2121
