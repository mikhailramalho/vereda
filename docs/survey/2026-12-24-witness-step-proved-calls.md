# Leave the proved error calls out of the witness step

After a k-induction proof of an unreach-call property, one more inductive step
checks guesses about loop values, so that the witness can state them. The
verdict is printed after it. In the full k-induction run of 2026-12-23, 9 tasks
finished their proof and then timed out there.

## What the step repeated

- It checked the error calls again, which the proof had just shown
  unreachable.
- It went on after every guess was refuted, with only those calls left.
- After dropping any guess it walked and solved everything once more. Only a
  proof over several call paths needs that.

On `sumt7` refuting the 12 guesses took about a second. The other 104 s went to
two more proofs of the program.

The step now checks only the guesses and the loop cuts their preservation
relies on. It stops when no guess is left, and repeats only when there are
several call paths. Every execution stops at an error call, so a guess kept up
to there says nothing about what follows; that is unchanged.

## Measurements

The 9 lost tasks, 240 s and 8 GB, on a loaded machine:

| | Before | After |
| --- | ---: | ---: |
| `sumt7`, `sumt8`, `sumt9`: time from proof to verdict | none in 240 s | 1.0 to 1.7 s |
| `hardness` tasks with a verdict, of 6 | 0 | 2, after 96 and 171 s |

An earlier run with less load gave a verdict for 3 of the 9 before the change.

Of 120 other tasks whose proof ran this step, drawn at random, 118 finished
within 100 s before and after. Their witnesses are the same, 2,113 invariants
in all, and the time after the proof went from 414 to 199 s in total.

## Not adopted

A limit of 2 s per query (#2589) gave all 9 a verdict, but its result depends
on the speed of the machine.

## Limits

The 6 `hardness` tasks spend their time on the guesses themselves, 124 to 388
checks over floating-point code. Ranges proved before the walk could replace
many of these guesses.
