# Pointer stores into live historical heap objects

The memory-safety induction step refused any pointer store whose target
might be an older generation of a loop allocation. A list-building loop
such as `last->next = p` therefore stopped at its first link, even after
the last two steps proved the target's extent and liveness.

## Change

A pointer store into a possibly historical object is now admitted when
three facts hold. The target is live (the loop proof from the liveness
step). Every SSA origin of the target has one constant extent. The stored
pointer is null, a global or a value whose history tag folds to false.
Constant extents now also follow allocation wrappers: functions whose
every return gives the same direct call, with scalar arguments mapped from
each call site. Recursion, operand bundles, linked library models,
adjusted pointers and sizes that are not constant stay opaque.

One site row stands for every generation at an allocation site, so a
strong update to that row would also update the other generations. After
any store to a possibly historical pointer, the step therefore havocs the
historical rows that points-to cannot exclude, together with their
provenance. The concrete arm keeps the written value.

## Soundness

The store's bounds check uses the common extent, and the liveness proof
covers the freed check. Havoc only weakens what the step knows. Pointer
loads from historical objects stay refused, so the step never reads back
a link that belongs to one generation. Integer loads still get
independent values. A leak in the step still meets the unconstrained
historical leak flag, so dropping a stored pointer cannot hide a leak.

An earlier draft admitted pointer stores without a known extent and gave
their historical arm a fresh bounds failure. That check could never hold
in the last iteration of the step, so it moved refusals forward without
any chance of a proof. Requiring the extent removes that branch.

Twin tests cover the cases. `kinduction_history_link` proves at k=1 on
ILP32 and LP64. `_false` (a store just past the previous node) and
`_partial_false` (a byte alias that changes the stored link) report
FALSE_DEREF. `_alias_false` reads `b->next` from an older generation:
that load stays refused and the base case reports FALSE_DEREF. `_lost`
reports FALSE_MEMTRACK. With four iterations, native ASan at both widths
reaches the closing abort in the safe case and finds a heap buffer
overflow in the three dereference twins. LeakSanitizer cannot run here.
The leak in `_lost` follows from the program text: only the last node
stays reachable.

## Measurements

The tasks are the 148 unresolved valid-memsafety TRUE tasks and 148
solved controls. Each ran for 60 s through `vereda-wrapper.py
--incremental-bmc --k-induction`, two at a time. This change ran on all
296. Main ran on the 16 unresolved tasks whose result or first refusal
changed against the nightly. The other 132 unresolved tasks timed out on
both this change and the nightly. The main control figures come from an
earlier base run of the same main commit.

| Set | main | this change |
| --- | --- | --- |
| Unresolved: TRUE | 12 | 12 |
| Unresolved: timeout | 136 | 136 |
| Controls: TRUE / FALSE_MEMTRACK / FALSE_DEREF / FALSE_FREE | 66 / 67 / 9 / 4 | 66 / 67 / 9 / 4 |
| Controls: timeout | 2 | 2 |
| Wrong verdicts | 0 | 0 |

The 12 unresolved TRUE results are the uthash `test7` tasks. Main
already proves them, so they do not come from this change, and this
change gives no new verdict. On four Broom tasks (`sll`,
`sll-shared-after`, `sll-shared-sll-after` and `sll-shared-sll-before`)
the step no longer meets a historical refusal and runs to the time limit.
The other Broom list builders store through `now = now->next`. That
target comes from a pointer load, which has no SSA extent, so those
stores stay refused. The next step for this family is pointer loads from
live historical objects. The controls kept their verdicts, in 352 s of
total wall time against 380 s for the previous base. `32_floppy.c.ll`
(87 s) and `27_exStbFb.c.ll` (0.9 s) took the same time on both builds.

Follow-up issues: none
