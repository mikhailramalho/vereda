# Loops the base case finished, inside inductive steps

`pals_STARTPALS_Triplicated.ufo.UNBOUNDED.pals` calls a loop of three
iterations four times before its main loop. Vereda gave each such loop an
inductive step of its own, and the first one never held (#2663).

A loop the base case has run to its end needs no step. Vereda already
retired such loops, but only when their function was not entered through a
call path, and a later step still replaced them by a transition. Now:

- A loop is retired when the base case proved all its claims and every loop
  that can lead into it is retired. That search follows calls, returns and
  functions whose address is taken, where it used to count every loop of
  another function.
- A later step runs a retired loop again within the bound that finished it.
  A loop that still has a back edge there stops the step. No size is tuned:
  the base case has already run the same iterations.
- No loop is retired while a recursion cut is open, since a deeper call may
  enter it again.

## Measurements

683 tasks were run once with each build on a busy machine, 60 s each. Nine have
a loop this retires. The other verdict changes were near the time limit in
tasks without such a loop. The nine, run again (instructions in user space):

| Task | Before (G) | After (G) |
| --- | ---: | ---: |
| pals_STARTPALS_Triplicated UNBOUNDED | no answer | 4.1 |
| pals_STARTPALS_Triplicated BOUNDED-10 | 7.4 | 3.4 |
| natsteven_sorts_sel_tract | 1.2 | 2.8 |
| natsteven_sorts_bub | 0.5 | 0.4 |
| 2SB, chgrp-incomplete-1 | 4.5, 45.4 | 4.5, 45.5 |
| 4SB, rm-1, pals_lcr.4 with Problem12_label09 | no answer | no answer |

24 programs whose error lies past the allowed bound, with the loop entered
again by recursion, a function pointer, longjmp, goto, atexit or a callback,
gave no wrong SUCCESSFUL.

The TDX tasks named in #2663 fail behind loops of 64 iterations and need a
larger bound in the base case, which this does not change.

Follow-up issues: #2663
