# Keep states apart by the scalar that guards an error call

Follows the ranges for every private scalar of 2026-12-23, which joins all
paths and callers. The join forgets which value of a lock goes with which
value of a flag, a result or a pointer. It left 306 of the 2,110 Linux driver
tasks with an expected TRUE unreach-call answer open.

## Method

The first walk is unchanged, but for a pointer it also tracks whether it is
null. If it reaches an error call, find what guards that call: the nearest
branches that decide whether it runs and read a private scalar, looking
through arguments, results and the branches that choose a phi's value. If no
branch in the function decides the call, its callers' calls are guarded
instead.

Then walk again once for each guarding scalar. States at a point stay apart
when that scalar has another value. Calls of a function stay apart by its value
at entry, and so do the function's returns. Registers belong to the state, so
a register keeps its value for each state too.

The program bounds the number of states. Only the constants it stores in the
scalar, compares it with or starts it with count; every other value shares one
state. Inside a state the ranges widen as before. There is at most one walk
for each guarding scalar. There is no limit to tune.

A walk stops when it cannot succeed: it has reached every call its scalar
guards, or one whose guards have all been tried.

## Why it is sound

Each walk follows every path up to a guarded call, whichever scalar guards
it, and is accepted only after a visit of every reached point changes nothing.
Suppose an execution calls `reach_error`, and take the first guarded call it
meets. No walk stops before that call, so every complete walk reaches it. The
proof needs a complete walk that does not.

A register holds one value until its definition runs again. The definition
dominates its uses, so a branch on an earlier comparison may narrow the
operands of that comparison. Where paths meet, registers defined below the
immediate dominator have no use left and are forgotten.

## Measurements

All 2,302 driver tasks with an unreach-call answer, proof step only.

| | Before | After |
| --- | ---: | ---: |
| TRUE proved of 2,110 | 1,804 | 1,968 |
| FALSE proved of 192 | 0 | 0 |
| Total CPU s | 536 | 637 |
| Largest peak MB | 395 | 529 |

No proof was lost. The new proofs take 0.18 s in the median. One takes more
than 5 s: `43_2a` bfa, 5 to 49 s.

The 164 new proofs were also run through `vereda-wrapper.py` with k-induction
and a 60 s limit, on a loaded machine. 163 answer TRUE, the slowest in 14.6 s.
`43_2a` bfa runs out of time. A random 16 of them all run out of time on main.

The 306 tasks by the kind of rule they check:

| Rule | Open before | Proved now |
| --- | ---: | ---: |
| Allocation flags and a lock | 126 | 94 |
| Lock state | 137 | 67 |
| Module reference count | 11 | 1 |
| Counter and others | 32 | 2 |

On 867 other reachability tasks, at most 8 per folder, 863 finished in both
runs of both builds. The best of two runs took 209 CPU s before and 228 s
after. The single runs varied from 209 to 331 s with the load. The change
proved six more of the TRUE tasks and lost none. The cost is in the ECA tasks,
whose error calls are guarded by many scalars. Run one at a time, twice:

| Task | Before s | After s |
| --- | ---: | ---: |
| `eca-rers2018/Problem17` | 9.2 | 14.8 |
| `eca-programs/Problem103_label49` | 8.7 | 11.1 |
| `eca-programs/Problem102_label25` | 7.4 | 9.6 |
| `eca-rers2018/Problem16` | 3.4 | 5.6 |

## Checks

- Of 4,352 other tasks with an expected FALSE unreach-call answer, one is
  proved: `busybox-1.22.0/printf-2`. All 14 error calls there need a null
  `result`, `convert` or `format`. The first is the address of a local, the
  second a named function, and the third has been read through before each
  test. A second reading of every caller agrees. The expected answer looks wrong. It was changed in 2023 and changed
  back in 2024.
- 10,000 random programs with locks, flags, pointers, loops, switches and
  recursion gave 5,825 proofs. None reached the error in 30,000 random runs
  each.
- Bugs put into the code on purpose were each caught by the random programs
  or by a regression test, except two that only cost precision or work.

Two k-induction tests now pass `--no-scalar-reachability`, since this proof
would answer them first. Two state closure tests got programs that a split by
one scalar cannot prove, because that flag also turns the closure off.

## Not adopted

- Splitting by all guarding scalars at once proved 170 tasks in a prototype
  where one at a time proved 163, but the states multiply: some tasks have 40
  such scalars.
- Keeping registers in the state in the first walk too proved 16 more of the
  867 tasks, but took 44 s more on `btor2c-lazyMod.unsafe_ridecore_array`.

## Limits

- Of the 142 tasks still open, the ones read by hand need other things: a
  heap cell that keeps its value between two tests, a counter that is the same
  after as before, or the effect of a function without a body.
- A property that needs two scalars split at once stays open.

Follow-up issues: none
