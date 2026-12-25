# Leak roots in active recursive calls

## Cause

The leak check at exit and at a return gave up as soon as one function was
on the active stack twice. The encoder holds one binding per IR value, the
latest call's, so reading a waiting call's registers through it would give the
wrong pointers. A block lost inside active recursion was never reported.

## Fix

A recursive call already sets a mark in the encoder's undo journal, so that the
caller's bindings can come back when it returns. One pass over the journal,
latest entry first, now gives the values each active call bound. A recursive
call's own values are only those bound after its mark: before that the encoder
still shows its caller's. The checks for named variables, later uses and stack
objects are the same as for a stack without recursion, and that stack takes the
same path as before.

A pass can drop a variable's value and leave a debug record without one. Such a
variable may hold any block, so a recursive stack with one in an active
function still makes no claim. Without this rule a struct copy that nothing
reads made the check report a held block as lost.

## Measurements

LeakSanitizer at -O0 was the reference for small generated recursive programs.
In four of them it kept a block that only a compiler temporary still pointed
to, and the check now reports that block; the source holds no pointer to it.

| programs | wrong SUCCESSFUL before | after | new false alarms |
| --- | --- | --- | --- |
| 400 with locals, arrays and calls | 27 | 5 | 0 |
| 400 with struct copies | 122 | 77 | 0 |

Of 20 memory-safety tasks, all have the same formula size on both builds, up to
the variation between two runs of one build. On 40 recursive tasks that use the
heap, 60 s each, no verdict changed. The added checks cost solver time on one of them:
tree_del_rec_incorrect went from about 3 s to 8 s.

## Not adopted

Treating each part of a split struct as its own variable (#930) found 61 more
lost blocks in 900 generated programs. It also reported a held block as lost
when the only other copy was in a variable whose record a pass had dropped.

Follow-up issues: #930
