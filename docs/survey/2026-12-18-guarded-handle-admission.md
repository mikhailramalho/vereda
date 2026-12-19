# Guarded threaded handle admission

Main (`2bcc43869`) and this change ran the eleven ILP32 task/property pairs with incremental BMC and k-induction, 120 seconds per pair, at most six concurrently. All eleven reproduced the generic final-admission refusal. Thread detection disables induction and uses bounded SC exploration. Temporary per-list reasons and rejected-access tracing identified the following groups; tracing was removed from the final code.

Nine pairs fail the opaque-handle overlap part of `heapInvalid` (walker shared-access admission): four numerical-integration properties, dynamic-array-race-3, and the four binomial variants. The check treated speculative handle addresses as unconditionally active and admitted whole-cell aliases only by term identity. Numerical integration rejects the create write at source line 145; dynamic-array-race-3 rejects the join-array read at line 54; the binomial race-2 and race-3 variants reject the ordinary `threads_total` read at line 60; binomial-race rejects its join-array read at line 63. The non-race binomial variant also rejects the `threads_total` read at line 60. The rejected pointers belong to a different guarded symbolic instance; storage admission itself succeeds, but the unconditional overlap predicate is satisfiable. The fix retains create execution guards and admits symbolic exact-cell aliases only for audited handle operations of the full handle width. Copies remain conservatively protected, including destinations also used by creates. Bounds, lifetime, partial overwrites, numeric observations and ordinary overlapping accesses retain their checks.

The driver task fails `heapInvalid` storage admission at `pc8736x_gpio_get`, source line 157 (`port_offset[port]`). The wrapper passes unconstrained `whoop_int` at line 399, and `minor >> 3` is not bounded to the port table. This is an actual potential out-of-bounds access outside the admission domain for no-overflow; changing that domain is separate from guarding opaque handles.

`order-missing-join` fails `synchronizationInvalid` through the shared-access admission loop (there is no heap, so that list receives the access obligations). The worker dereferences the stack argument at source line 25; main passes `&id[i]` at line 43 but joins only SHARDS-1 children before its stack lifetime ends. A remaining worker can access expired stack storage. This refusal is retained.

After the overlap fix, `thread-join-binomial-race` reaches a further `heapInvalid` storage refusal: its worker reads the handle array at line 63, while main joins only thread 1 at line 82 and frees the array at line 84, leaving root thread 0 unjoined. This differs from the repaired overlap predicate and remains refused.

Each obligation list now has a distinct permanent reason: shared pointer escape, shared heap access, pthread handle storage, synchronization/shared storage/initialization, and atomic end. The original generic reason remains only the fallback.

All task paths below are relative to the benchmark C directory. U denotes UNKNOWN with the original generic admission reason; heap and sync identify the new refusal strings. Timeouts are the 120-second limit, not verdicts.

| Task | Property | Before | After |
|---|---|---|---|
| pthread-C-DAC/pthread-numerical-integration | no-data-race | U (67.9 s) | timeout (120.1 s) |
| pthread-C-DAC/pthread-numerical-integration | no-overflow | U (76.4 s) | timeout (120.1 s) |
| pthread-C-DAC/pthread-numerical-integration | unreach-call | U (47.5 s) | timeout (120.0 s) |
| pthread-C-DAC/pthread-numerical-integration | valid-memsafety | U (62.3 s) | timeout (120.1 s) |
| pthread-driver-races/char_pc8736x_gpio_pc8736x_gpio_get_pc8736x_gpio_set-set_ovfl | no-overflow | U (7.0 s) | UNKNOWN: heap access (3.0 s) |
| pthread-overflow/order-missing-join | no-overflow | U (4.5 s) | UNKNOWN: sync storage (1.2 s) |
| pthread-race-challenges/thread-join-array-dynamic-race-3 | no-data-race | U (1.2 s) | FAILED (data race) (0.8 s) |
| pthread-race-challenges/thread-join-binomial-race-2 | no-data-race | U (55.1 s) | timeout (120.0 s) |
| pthread-race-challenges/thread-join-binomial-race-3 | no-data-race | U (49.6 s) | FAILED (data race) (117.4 s) |
| pthread-race-challenges/thread-join-binomial-race | no-data-race | U (29.8 s) | UNKNOWN: heap access (40.1 s) |
| pthread-race-challenges/thread-join-binomial | no-data-race | U (34.6 s) | timeout (120.0 s) |

The safe and `_false` `thread_handle_guarded_array` twins exercise heap handle arrays with a symbolic count, creates, joins and a post-join assertion. Both verifier widths are checked. The safe twin changes from the generic admission UNKNOWN to SUCCESSFUL in each width on a scratch reconstruction of the original walker; the false twin is FAILED both before and after. The final twin rerun reports `100% tests passed, 0 tests failed out of 4`. Native 64-bit clang ASan+UBSan replay returns 0 and 42 respectively with leak detection disabled (the sandbox prevents LeakSanitizer ptrace). Native 32-bit sanitizer linking is unavailable because the installed clang has no i386 ASan runtime. Existing concurrency tests continue to audit numeric and partial handle accesses; six diagnostic expectations were updated for the new synchronization reason.

All 870 Vereda tests matching thread, pthread, race or sc_ pass, except `sc_native`, which times out as it does on main.

Follow-up issues: none
