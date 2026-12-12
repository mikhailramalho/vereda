# What reads the encoder's facts before a loop header sets them (#1575)

Recorded 2026-12-12. Audit; no verifier change beyond the one for #1574.

## The question

`block()` sets `enc.facts` to the facts common to a block's arrivals before it
walks the block. Some work at a loop header runs before `block()` is called for
the header, so it sees whatever facts the block walked last left behind. At two
points those belong to another path. First, when a walk resumes at a loop
checkpoint: `Incremental::advance()` restores the saved facts only for a call
checkpoint, so `loop()` starts under the facts the previous bound's walk ended
with. Second, in the inductive step: `induct()` walks the code after the loop
before the next header iteration, so that iteration starts under the facts of
the function's last block. #1574 was one reader caught by this: `holds()` read
candidate operands under those facts, narrowed an assumed candidate, and gave
wrong SUCCESSFUL verdicts. The fix for #1574 swaps each arrival's own facts into
`holds()`. This audit looks for every other reader.

## The readers

Facts reach code through `enc.facts` itself, `enc.value()` (which rewrites a
bound term by the facts' equalities), `enc.assuming()`, `single()`, learned
facts, and memory's `known` callback. Memory's path context (`mem.setContext`)
is just as stale at these points, so its readers (`side()`, `addressEntails()`)
are listed with them. Each reader below runs, after a loop-checkpoint resume or
after the step's walk of the code after the loop, before the header's `block()`.

- `holds()`, through `candidates()`, in `loop()` for the base case's candidates,
  in `induct()` at every step iteration, and in `innerTransition()` and
  `transition()`. It read the candidate's operands other than header phis
  (values defined before the loop, arguments, the two sides of an `ifSignedLE`
  guard, a global's load) with `enc.value`. That narrowed values, which in the
  step narrowed the assumed candidate and with it the arrival's guard and facts.
  It is fixed by the change for #1574; the swap covers the guard's operands and
  the global loads too. The global loads use a constant address, so memory's
  stale context plays no part.
- `candidates()` assuming a candidate learns it into each arrival's own facts
  (`enc.learn(h, a.facts)`). Learning reads only the facts it writes into.
  Not affected.
- `checkpoint()` saves `enc.facts`. At a loop checkpoint these are the facts of
  the last block walked (a body block of the previous iteration, or the code
  after the loop in the step), not the header's. `advance()` never restores
  them for a loop checkpoint, so nothing reads them. Restoring them there, as
  the issue suggested, would be wrong on its own: it would bring back another
  path's facts. It would be right only if the checkpoint also took the facts
  common to the header's arrivals, and nothing below needs that.
- `summarise()`, tried again at a resumed loop with the resume iteration as its
  first. It evaluates the trip count, the start address and the exit values
  with `evaluate()`, which reads bindings through `enc.bound()` and so applies
  no facts, sets `enc.facts` to the arrivals' common facts itself before the
  loop's exit, and walks its iteration from `block()` on the header. Not
  affected.
- `recurrentVisit()` (termination): header phis from the arrivals, and bytes
  loaded at constant global addresses from the merged state. Loads at constant
  addresses use neither facts nor the path context. Not affected.
- `iterateRest()` (termination) and the step's `induct()` on its first visit,
  `innerTransition()` and `transition()`: each sets the memory context to the
  arrivals' guard and passes their common facts to `anyIteration()`, which uses
  them for its allocation choices. `anyIteration()` still reads a few values with
  `enc.value()` under the encoder's facts: the address of a pointer slot defined
  before the loop, and the objects a pointer phi or a written object rests on
  that are neither allocas nor instructions. These are global, constant or
  argument pointers; malloc results and allocas are constant object/offset
  pairs, so as far as the code reads no learned equality can rewrite them. Of these callers only
  `iterateRest()` runs at a resume point. A reader in principle, which no
  program here could reach.
- `unwound()`, `claim()`, `unreachable()` and `canCheckpoint()` work on the
  arrivals' guards alone, and `endless()`, `testedBody()` and `boundUnwinding()`
  on the IR alone. Not affected.
- After `loop()` returns at a resume, `finishRegion()` walks the blocks after
  the header, and `drive()` returns into suspended callers, whose saved facts
  `leave()` restores. Each sets its own facts. Not affected.

## What could be shown

On main, the tests of the #1574 change give wrong SUCCESSFUL verdicts, and a
variant without the inner loop, which resumes the step at each bound, gives the
right FAILED (the #1574 survey found that the resumed walk on main drops a true
candidate there); with the #1574 change all are right. No reader other than
`holds()` was found to change a verdict.

To look for one, a variant of the walker that set the header's common facts and
guard context before every header visit (at `loop()` entry, at each iteration
of `loop()`, `induct()` and `sequentialInduct()`), took the checkpoint's facts
after that, and restored them in `advance()` for loop checkpoints too, was run
against the #1574 change alone on the 214 unreach-call tasks of loop-lit,
loop-new, loop-invgen, loop-simple, loop-acceleration, loops-crafted-1,
loop-zilu and loop-crafted, with k-induction and a 25 second limit. Both gave
the same verdict on every task (134 SUCCESSFUL, 25 FAILED, 55 out of time), none
wrong. Hand-written variants that put an `ifSignedLE` guard's operand or an
outside value under facts from the code after the loop were also right with
the #1574 change alone. The variant was not kept: it adds a second computation
of the header's common facts per visit and guards against no reader that can
be shown.

Follow-up issues: none; if a later change makes a header helper read
`enc.value()` or the memory context before `block()`, it should take the
arrivals' facts as `holds()` does.
