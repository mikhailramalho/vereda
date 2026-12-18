# Symbolic whole synchronization storage

Main refused both LP64 tasks before SC
constraints could resolve their once-control pointers. Both YAML files specify
`no-data-race` with expected verdict false, despite their `norace-` names.

| Task | Property/model | Before | After |
| --- | --- | --- | --- |
| pthread-once/norace-race-distinct-once-state | no-data-race / LP64 | UNKNOWN: synchronization needs resolved whole-object storage | FAILED: data race in fun |
| pthread-once/norace-race-once-pointer-changes | no-data-race / LP64 | UNKNOWN: synchronization needs resolved whole-object storage | FAILED: data race in init0 |

Each run used incremental BMC and k-induction with a 120-second limit and an
8-GiB address-space limit. The threaded backend uses bounded SC exploration
without induction. Neither task timed out or encountered a further refusal.

The common once/semaphore/barrier operation path now enumerates registered whole
objects and eligible global and bound stack storage. Each transition uses full
pointer equality, including zero offset. The result and continuation are merged
under those selections. Distinct object identities make the selections mutually
exclusive. A separate admission obligation requires their union to cover the
original call guard. It is discharged after the SC read-from constraints, rather
than assuming that the pointer is valid. The uncovered continuation remains live
so later blocking cannot erase the obligation. Checked heap-condition resolution still precedes the split, preserving field
initialization discovered through allocation guards. Existing storage initialization,
lifetime, family and raw-access checks still apply to each candidate.

LLVM represents once controls as plain i32. Newly discovered once controls must
carry the source pthread_once_t typedef in debug information; an unrelated zero
integer is not a candidate merely because its representation matches. Already
registered controls retain their established storage role. Missing source type
information conservatively limits discovery rather than widening admission.

Regressions cover nondeterministic selection of a control passed to a worker,
and an SC pointer publication changing the control after a join. Both have safe
and false twins at ILP32 and LP64. All eight changed from the whole-object refusal
to their expected SUCCESSFUL/FAILED verdict. Four additional cases select an
interior address or an ordinary integer and remain UNKNOWN, now through the
post-SC admission audit. Native replay selects only their defined valid arm.

The LP64 tests agree under clang ASan+UBSan (0 for safe, 42 for false).
The ILP32 twins have the same source apart from the data model.

All 467 Vereda tests matching thread, pthread, once, sem, barrier or race pass.

Follow-up issues: none
