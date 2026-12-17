# Mutex subobjects in finite SC exploration

The first call to pthread_mutex_init on an array element at offset zero
was treated as an operation on the whole global. The scalar initializer
check then failed. Nonzero field offsets failed the resolved identity
check even with a constant index.

For a writable global definition the walker follows the LLVM array stride
and unpacked record layout at a concrete offset. Only the start of a
typed mutex qualifies. This avoids enumerating unused elements and lets
ordinary data occupy adjacent bytes. Each such range has its own SC
owner state, initially uninitialized. As for shared stack fields, an
attempted lock remains observable even when blocked. A symbolic pointer
can select an encountered range or a default scalar mutex only after
proving coverage under the call guard. The SC checks still reject use
before initialization and raw memory overlap.

## Results

Each row used the task property and ILP32 with incremental BMC and a
60 second limit. The first rejection comes from the thread encoder
before sequential fallback.

| Task | First rejection | Result |
| --- | --- | --- |
| 05-lval_ls_13-idxunknown_lock | Array as scalar initializer | False, data race |
| 06-symbeq_03-funloop_simple | Nonzero record field | False, data race |
| 06-symbeq_05-funloop_hard2 | Nonzero record field | True, memory safety |
| 09-regions_11-arraylist_nr-deref | Array as scalar initializer | False, null dereference |
| 09-regions_12-arraycollapse_rc | Array as scalar initializer | Timeout |
| 09-regions_13-arraycollapse_nr | Array as scalar initializer | Timeout |
| 28-race_reach_70-funloop_racefree | Nonzero record field | Timeout |
| 28-race_reach_72-funloop_hard_racing | Nonzero record field | Timeout |
| 28-race_reach_76-tricky_address3_racefree | Nonzero record field | Timeout |
| bounded_spsc | Empty inline assembly barrier in vatomic32_write | Unknown |
| clhlock | Empty inline assembly barrier in vatomic32_write | Unknown |
| one_time_barrier_twice_2t | Unresolved stack barrier mutex field | Unknown |

All four verdicts agree with the task metadata. The five timeouts
reached the walk at bound seven. The race_reach macros also create
10,000 threads. The barrier program passes stack objects indirectly
through an array of arguments. Global layout resolution leaves that
lifetime question and compiler barriers unchanged.

The safe and failing tests select array elements and nested fields
symbolically. Both widths passed the verifier checks and native
ASan and UBSan replay. The native run selected index one and completed
the child before the parent update, yielding exit codes 0 and 42.

Follow-up issues: #2117
