# Private pthread handle writes under valid-memsafety

The ILP32 pthread tasks reorder_2-2, reorder_5-2 and twostage_3-2 are
labelled false for valid-deref. Each reads two thread counts from the
command line, keeps only positive ones, and declares one array of
pthread_t per count. A count of 1073741824 fits a positive int, and four
bytes per handle make the array size wrap to zero. The first
pthread_create then writes its handle outside the array.

Native runs agree. Built at 32 bits with AddressSanitizer and run with
the counts 1073741824 and 1, all three programs stop with a write fault
inside pthread_create, and with the counts 1 and 1 they end normally. A
reduced program reports the array size as zero and a
dynamic-stack-buffer-overflow at the first handle. The C library's write
is not instrumented, so the sanitizer names the fault or the read of the
handle that follows, not the write itself.

## Cause

The thread walker first tries to prove that the storage of a private
handle is readable. When it cannot, it records an admission obligation,
and the admission audit answers UNKNOWN as soon as one obligation can
fail. The ordinary bounds claim for the write was emitted too, but an
out-of-bounds handle always fails the obligation first, so the claim was
never decided.

## Fix

Under valid-memsafety the walker now emits the bounds claim for an
unproved private handle before the worker starts, and only the paths
without that violation spawn the worker and continue. The admission
obligation stays on those remaining paths, so a handle that is unreadable
for another reason, such as an expired local, still gives UNKNOWN. The
alignment obligation and the check that the start routine is a known
function keep the guard of the attempted call, so a bounds violation
cannot hide an unresolved worker.

This is sound because the claim and every obligation are decided under
the same constraints. If the claim cannot hold there, the narrowed guard
equals the old one in every model and nothing changes. If it can hold,
the execution has a real out-of-bounds write at the create, the answer is
FALSE, and what the program does after it does not matter. Cutting a path
at a violation is what the walker already does for the assumed iterations
of the inductive step.

Other properties are unchanged: the new branch is taken only under
valid-memsafety, and elsewhere the handle check runs where it did, on the
spawned paths. Shared handles keep their event and lifetime checks.

## Results

Incremental BMC with k-induction, 60 s, ILP32:

| Task | Label | Before | After |
|---|---|---|---|
| reorder_2-2 | false(valid-deref) | UNKNOWN | FALSE_DEREF, line 53 |
| reorder_5-2 | false(valid-deref) | UNKNOWN | FALSE_DEREF, line 53 |
| twostage_3-2 | false(valid-deref) | UNKNOWN | FALSE_DEREF, line 111 |

A sample of 40 other tasks from the Concurrency set (20 valid-memsafety,
20 no-data-race) gave the same verdict before and after on every task:
13 TRUE, 14 FALSE and 13 timeouts, none wrong.

Thirty small programs were run at both widths under valid-memsafety,
unreach-call, no-data-race, valid-memcleanup and termination, with the
expected answer taken from AddressSanitizer and UBSan runs on forced
inputs. They put the handle on the stack, on the heap, in a
variable-length array and in a global; index it in bounds, one past, far
past, below zero and symbolically; create a second thread after a guarded
or unguarded bad create; and read a handle while pthread_create writes
it. Sixteen valid-memsafety runs moved from UNKNOWN to FALSE_DEREF, all
on programs with a real violation. The other 284 runs gave the same
answer before and after, and no run of either build was wrong. A constant
out-of-bounds handle in a global still gives UNKNOWN, since shared
handles do not take this route. ThreadSanitizer does not see the C
library's handle write, so the two racing programs are false by the C
rules only; Vereda reports the race on the global handle and UNKNOWN on
the local one, before and after.

The regression tests cover both widths: a constant, a symbolic and a
looped index with safe twins, a wrapped variable-length array with a
guarded twin, a later violation on the path that continues, and the
alignment and unresolved-worker obligations next to a bounds violation.

Follow-up issues: none
