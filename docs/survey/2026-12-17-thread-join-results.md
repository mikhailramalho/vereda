# Thread results that leave private storage

Issue #2120. A `pthread_join` that reads the worker's result was admitted
only when the result was defined and pointed to null, a global or a heap
block. Three sampled tasks stopped there with `observed thread result must
be defined and not escape private storage`, and a fourth stopped later in
the shared-storage audit.

## Causes

`lookup-wrong-key` returns `&keys[i]` from inside a loop or null after it.
The result is shared storage, but the definedness walk followed the return
phi's operands to every incoming value, including one only on an edge that
never returns. The phi was judged possibly undefined.

`dangling-local` returns the address of the worker's own local and the
joining thread dereferences it. The result check refused the whole program
instead of reporting the dead object.

`nthreads-join-results` returns integers cast to pointers and the joining
thread casts them back. Every `ptrtoint` counted as a published pointer, so
the recovered integer had to point to shared storage.

## Fix

The walker records each phi's definedness on the edges that carry its value,
next to the SSA values, and uses it while the phi keeps the value it was
recorded with; otherwise it falls back to the operand walk. A
`pthread_exit` argument now gets the same definedness check as a return.

The join no longer restricts where the result points. Accesses through it
keep the existing admission: globals, heap blocks and live shared stack
objects are valid. Under valid-memsafety, a worker's local reached after
the worker ended is admitted as a dead object, so the access is reported as
`dereference failure: invalid shared access`; under other properties it is
still refused. Publishing such a pointer to shared memory is still refused.
A `ptrtoint` of a value equal to a result the same thread joined does not
publish a pointer: the worker is gone and the integer is only a number.

## Measurement

Pthread-join-result (all six properties) and 31 pthread-overflow tasks
(30 sampled plus `nthreads-join-results`), BenchExec options, 60 s,
current main against this change.

| task | expected | main | change |
|------|----------|------|--------|
| pthread-join-result/dangling-local (valid-memsafety) | false | unknown | false |
| pthread-join-result/lookup-wrong-key (unreach-call) | false | unknown | false |
| pthread-join-result/lookup-wrong-key (valid-memsafety) | true | unknown | true |
| pthread-overflow/nthreads-join-results (no-overflow) | false | unknown | timeout |

No other verdict changed and no time moved by more than 0.3 s, except
`count-scale` (0.6 s to 0.9 s). `nthreads-join-results` needs eight workers
to overflow; with `--unwind 9` it reports the overflow in 82 s.

Regression pairs `sc_join_{heap_alias,lifetime,selection,int_result}_{safe,false}`
cover heap, dead local, global and integer results at both widths; each
gives the expected answer natively under ASan and UBSan.

Follow-up issues: none
