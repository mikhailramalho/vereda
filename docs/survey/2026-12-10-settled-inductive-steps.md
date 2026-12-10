# Keeping inductive steps that a candidate change cannot reach (#1306)

With several loops, k-induction solves one inductive step per loop header in
a round. When the step of loop j changed the shared candidate list (dropped a
refuted candidate, or added relational ones), the driver copied the list to
every other step, threw their solvers away and started the round again at
loop 0. Every step before j was solved again, and so was j itself, although
it had just held with the very list it left behind.

A step's formula reads the candidate list only where the walk evaluates it:
`candidates()` in the walker, called at the step's own header, at the
headers of the loops it walks as transitions (whose candidates it assumes),
and at refined inner headers. Each candidate is evaluated only at its own
header (`evaluable` requires `c.header == l->getHeader()`), relational
ones included: their terms may name values defined elsewhere, but they are
tested only on arrivals at that one header. So a change to
the list at headers a step never evaluated leaves its formula as it was, and
solving it again can only give the same answer.

## The change

The walk now records, in `Candidates::headers`, every header at which it
evaluated the list; `inductiveStep` clears the record whenever it starts a
fresh walk, so a held step's record covers exactly the walk (and resumed
prefix) whose formula was solved. The round in `run` keeps a `settled` flag
per step: set when the step holds at this bound. When step j changes the
list, the driver pairs the old and new lists, takes the headers of the
unpaired candidates on either side as the change, and unsettles only the
steps whose record meets it. The round restarts from loop 0 as before but
skips settled steps, so it resumes at the first affected one. Step j itself
stays settled when it held, since `inductiveStep` returns only after solving
the list it ends with. A step that did not hold is never settled: after an
inconclusive answer `restore()` may put suspended candidates back and later
calls carry rejection history, so its next run is not provably the same.

The lists are still copied to every step and their solvers still reset (the
retained walk keys candidate claims by address in the list and records check
indices by position, which a new list invalidates). A settled step's
evidence, used for witness invariants, is moved to the positions of the new
list, since it is not walked again to rebuild it.

Within one function this mostly saves j's own second solve: steps run in
`inductionHeaders` order, which for one function's top-level loops is the
reverse of program order, so the earlier steps walk j's loop as a transition
and really are affected. The steps before j stay settled when their loops
come first in the program, as with a loop in main followed by a call to a
function with a loop.

## Numbers

`--k-induction --max-k-step 2`, unreach-call, CPUs 66-68, F wrong range
candidates per loop, two loops; all runs UNKNOWN at bound 2 in both builds.
gen.py and gen2.py are #1239's probes (sequential loops in main), gen3.py
puts the two loops in the two branches of an if, gen4.py moves the second
loop into a function main calls after the first. Solves are the "Solving
inductive step" lines, time is the sum of the step solving times.

| probe | F | solves before → after | step solving s before → after |
|---|---|---|---|
| gen.py | 8 | 21 → 20 | 0.15 → 0.12 |
| gen.py | 16 | 37 → 36 | 1.35 → 1.16 |
| gen.py | 32 | 69 → 68 | 16.9 → 11.1 |
| gen2.py | 8 | 21 → 20 | 0.035 → 0.034 |
| gen2.py | 16 | 37 → 36 | 0.097 → 0.092 |
| gen2.py | 32 | 69 → 68 | 0.27 → 0.27 |
| gen3.py | 8 | 23 → 22 | 0.11 → 0.10 |
| gen3.py | 16 | 39 → 38 | 1.33 → 1.15 |
| gen3.py | 32 | 71 → 70 | 20.6 → 17.6 |
| gen4.py | 8 | 23 → 21 | 0.14 → 0.12 |
| gen4.py | 16 | 39 → 37 | 1.80 → 1.47 |
| gen4.py | 32 | 71 → 69 | 29.3 → 23.2 |

On gen4.py with F = 32 the first loop's step (2.7 s a solve) is solved once
at bound 1 instead of three times; the next bound walks it afresh instead of
resuming it, at the same 2.8 s. In gen3.py the first step walks the other
branch's loop as a transition before reaching its own, so the second loop's
drops still unsettle it. With #1307 dropping many candidates per walk, the
saved solves become a larger share of a round.

## Tests

`tests/vereda/kinduction_settled_step_safe.c` (-m32 and -m64) has main's
loop first and a callee's loop second whose step drops a wrong interval
candidate that sits before main's invariants in the list. It expects the
proof with three step solves at most (the old round took five) and both of
main's invariants in the witness, which needs the evidence moved; without
that move one invariant is lost. The program runs natively under ASan and
UBSan without reaching the error. The Vereda suite passes.

Follow-up issues: a step j that is inconclusive and changed the list is
still solved again after the restart, with the same list, even when no step
before it is affected (5.4 s of gen4.py's 23 s at F = 32); showing that its
answer cannot change needs care with `restore()` and the rejection history,
so it is left as is. Keeping a settled step's solver across a list change
would also let the next bound resume it, but needs claims keyed by something
other than the candidate's address.
