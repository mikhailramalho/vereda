# Keep the pointers a leak check needs

## Cause

Two cases on main reported a block as lost that a variable still held at exit.

SROA and InstCombine delete a value that only a debug record uses, and a local
that is only written. After `t = s; s.x = NULL; exit(0)` with t never read,
nothing in the IR held the block. The check for unused loads deleted the
load of `p = s.x` in the same way.

Tail-call elimination made one frame of all the waiting calls of
`down(n - 1);`, so each round of the loop overwrote the previous call's
pointer.

## Fix

When leaks are checked, a call to a bodyless function uses each pointer that a
debug record names or that a store puts in a local, from before SROA until
after the last combining pass. The calls are gone before the walk. A named
local that SROA leaves in memory stays there, held by the same no-op call as a
local array.

A waiting tail call does nothing more once the inner call returns, so what it
alone held is lost at that point in either form. Its variables matter only to a
leak check that runs while it waits: where the program ends, or where another
function returns. Tail-call elimination therefore still merges the frames of a
function that calls only itself and what the walker answers without a body
(intrinsics, `__VERIFIER_nondet_*`, checks), unless the program starts threads.
Any other function keeps its frames when they hold a pointer. An unknown call
counts as one that runs a check, so the rule errs by keeping frames, which costs
proofs, not verdicts: a kept frame is what the program has. A call result held
as a leak root would keep the recursive call from the tail, so that hold goes
before the pass.

Keeping the frames of every function with a pointer in them lost the 64-bit
k-induction proofs of rec_strlen-alloca-1, selectionSort_recursive and
insertionSort_recursive, which the 24 recursive tasks compared at first did not
include. With this rule all three are proved in main's time.

A finer rule would ask whether a pointer in the frame can hold a heap block. The
points-to analysis answers that, but it belongs to a later stage than this pass.
Merging because the block is also passed on is not enough: the last call can
clear its parameter while a waiting call still holds the block.

With the copies kept, each part of a struct that SROA split can be tracked as
its own variable (#930). A record without a value, or one that overlaps
another part, still keeps every pointer the variable ever had as a root. A
recursive stack still makes no claim when a pass dropped a value, but no longer
because of an integer too narrow to hold an address.

## Measurements

LeakSanitizer at -O0 was the reference for generated programs.

| 200 programs each | wrong SUCCESSFUL before | after | wrong FAILED before | after |
| --- | --- | --- | --- | --- |
| recursive, struct copies | 62 | 0 | 7 | 0 |
| struct copies and loops | 17 | 0 | 29 | 0 |
| recursive, locals and calls | 15 | 0 | 6 | 0 |

"Before" also lacks the roots of active recursive calls (#931). In 39 more
programs LeakSanitizer kept a block that only the temporary of a returned
struct still pointed to. With that temporary written out of the source it
reports them all, as Vereda does.

On 600 more programs, each with one tail-recursive function that passes, stores
and drops pointers, main reported 31 false leaks and missed one; now none
differs from LeakSanitizer.

Of 328 memory and termination tasks with a recursive function, nine keep
recursion that main merges: 20020406-1, six rec_malloc_ex tasks, tree_max and
tree_max_incorrect. Seven keep main's verdict at both widths; the other two run
out of 60 s in both builds.

No verdict changed on 32 valid-memsafety and 8 valid-memcleanup tasks, 60 s
each. Of 20 formulas dumped at bound 4, 16 kept their size and the largest
change was 2.8 %.

Follow-up issues: none
