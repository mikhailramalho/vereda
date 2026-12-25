# Addresses of join results

A join result is a free pointer until the workers have been walked. Reading it as
an integer (`(long)r`) or storing it added the base of the object it names to its
offset. The object was still unknown, so the base was a choice over every object
of the program, one per thread function in a table of start routines.

The address is now a symbol of its own, made when something first asks for it.
Once every worker is walked, the constraint that ties a completed join to its
worker also ties this symbol to the address of the value that worker returned.
If nothing asked for the address, no symbol is made and nothing changes.

No target is lost. The symbol starts with no constraint, so it can hold every
address. The join then equates both the pointer and the symbol with the same
return of the same worker, and the address of that return is still its base plus
its offset. Returned values cover both `return` and `pthread_exit`. A worker may
return the result of its own join, so every returned address is built before any
symbol is settled. A load gives back the pointer behind the symbol only where the
stored object is that pointer's object; other bytes decode as before.

The second change is in the decoding of integers as pointers. An address that is
surely below 4096 is no longer compared with globals, stack objects and functions:
the layout puts each of those at 4096 or above, and none that exists wraps. Heap
blocks may lie lower and are still compared. The test is on the term alone, so an
address that might be 4096 or more is compared with every object.

Instructions executed, 64-bit unless noted; the verdict is the same on both sides:

| Program | before | after |
|---|---|---|
| `mem_small_integer_function_table_safe` | 5.97 G | 0.29 G |
| `sc_lifecycle_integer_result_table_safe` | 21.9 G | 13.7 G |
| 64 live thread functions, result compared | 88.1 G | 16.7 G |
| 64 direct thread functions, result compared | 65.5 G | 12.9 G |
| `pthread-overflow/nthreads-join-results` (32-bit) | 22.4 G | 6.2 G |

The second change alone made some of the 64-function programs slower (22 G to
102 G on `sc_lifecycle_integer_result_table_safe`),
so both are kept. One program got slower: a worker fills a table of start
routines, and main compares the returned function pointer both as an integer and
as a pointer, next to a detached thread. It went from 4 to 6 G to 41 to 74 G, and
stays UNKNOWN on both sides.

On 37 sv-benchmarks concurrency tasks at 60 s no verdict changed. Only
`nthreads-join-results` moved by more than the noise among the solved ones.

Follow-up issues: none
