# Suspended thread roots at process exit

An SC prefix can stop before an instruction or inside a blocking operation.
Either way, the thread can still own an allocation when another thread
terminates the process. Issue #33 identified list operations in which the
worker has allocated a node and is waiting to link it into the shared list.

For valid-memsafety, capture the interrupted frame and its callers at the
point where a thread reaches an instruction but cannot continue. Each root
is conditional on that particular suspension, so a pointer overwritten
later or held by an already returned worker does not survive. A pending
return still has its frame. Include the current instruction's operands,
precise source pointer assignments and dominating live SSA values. A coarse
function-wide debug binding can refer to an earlier iteration, so it cannot
justify a suspended root.

For private stack slots the snapshot supplies the initialized pointer.
For stack objects shared with other threads, the last writer can be
another worker. Decode the final SC bytes under the guard that keeps the
slot in scope, as for global roots. The ordinary heap graph then propagates
reachability. If a lost allocation could still be held by an interrupted
thread with incomplete root information, the result stays UNKNOWN.

The regressions cover a worker between allocation and free, an interrupted
caller with a volatile pointer, an overwritten slot and a foreign store
into the suspended main thread's record.

## ILP32 valid-memsafety checks

I used the C inputs in goblint-regression with a 4 GiB address-space
limit. On e14036d29, incremental BMC returned UNKNOWN for 09-regions_02-list_nr
and 09-regions_06-ptra_nr with the suspended roots diagnostic. Both now
verify in under five seconds. The two array tests exceeded 100 seconds
with incremental BMC on the baseline and the first patched build. For
09-regions_09-arraylist and 09-regions_11-arraylist_nr I therefore used
`--unwind 11` to cover the ten iterations directly and allowed up to
300 seconds. Both verify, including all unwinding assertions.
