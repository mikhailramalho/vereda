# Termination: the walk no longer unwinds loops SCEV bounds (#363)

Recorded 2026-12-05.

## What changed

Under `--property termination` a program was `TRUE` either because SCEV
bounds every loop and nothing recurses (no walk), or because the walk
unwound every run within its bound
(`docs/survey/2026-11-27-termination-scev.md`). A program with one loop SCEV
counts by a nondet `n` and one it cannot count got neither: the walk had to
unwind the first loop, which no bound does.

Now, when the walk reaches the bound in a loop SCEV bounds by a non-constant
count, it raises no unwinding check there. It walks one iteration from a
state that covers the start of every iteration left, as the loop transition
relation does (`docs/survey/2026-11-27-loop-transition-relation.md`): each
header phi a fresh value, each object the loop may write havocked, the rest
of memory as the loop finds it. The paths that leave the loop in that
iteration go on after it; its back edges are dropped, since the havocked
state already covers them. So only the loops SCEV cannot count, and
recursion, decide the bound. The code is `iterateRest` in
`src/walker/walker.cpp`; the pre-state code of `transition()` moved to
`anyIteration`, which both use.

## Why it is sound

- The loop ends: `getSymbolicMaxBackedgeTakenCount` is computable, which
  bounds the back edges taken per entry. It is the same count, on the same
  flag-free IR, that the static proof rests on, and the earlier survey gives
  the argument. SCEV counts registers only, so a body that calls functions
  or reads memory does not change the count; a loop whose exit reads memory
  is not counted and still unwinds. A function with an `llvm.assume` is left
  out: SCEV takes the condition as known, and the walker ignores the call,
  so the count may not hold on the paths where it is false.
- Each iteration ends: the havocked iteration walks the body as any
  iteration does, so its inner loops get their own unwinding checks (or the
  same treatment), its calls are walked, and recursion is checked, all from
  a state that covers every reachable one. A check that can fail there
  answers `UNKNOWN`, never a wrong `TRUE`.
- What follows the loop is covered: every state at the header in iteration
  `i` or later is within the pre-state, so every exit is among the exits of
  the havocked iteration. `anyIteration` throws when it cannot place a write
  (a heap object, a pointer argument or one loaded from memory), when a
  written object may hold pointers, or for a pointer phi; the loop then gets
  its unwinding check as before.
- Under incremental BMC the walk takes a checkpoint there, as before an
  unwinding check, so a deeper bound resumes the loop and unrolls it
  further. When every path leaves the loop within the bound, the havocked
  iteration's guard is unsatisfiable, so the walk can answer `TRUE` at any
  bound where it could before.

Tests: `termination_scev_loop_skip_true.c` (`TRUE`; before, an
error exit after 43 s), and three that must stay `UNKNOWN`: with the header phis kept
instead of fresh (`termination_scev_loop_skip_unknown.c`,
`termination_scev_loop_skip_call_unknown.c`) or without the havoc of the
written array (`termination_scev_loop_skip_writes_unknown.c`), the change
answered `TRUE` on them, which is wrong.

## Constant counts are still unwound

A first version also treated loops with a constant count this way. It lost
62 uthash tasks: the hash loop over the four bytes of a key, havocked at the
small bounds, made every bucket possible, and the walk after it, with
symbolic offsets into the heap, went from 0.2 s to more than 3 s a bound.
Before, the walk stopped at the hash loop until the bound passed 4 and then
had exact values. A loop SCEV bounds by a constant is unwound completely
once the bound reaches its count, so it gains nothing from the havoc; it is
now left out.

## Measurements

The Termination categories of the pinned SV-Benchmarks (55691fce), 2,634
tasks, `--property-file termination.prp` with `-m32`/`-m64` from the task,
incremental BMC as `vereda.py` runs it, 60 s and 4 GB each, 10 at a time.
A loop census of the functions reached from `main` (SCEV's symbolic maximum
computable or not) splits them as: 1,254 with only loops SCEV cannot count,
966 with only loops it counts (or no loop), 414 with both. Of these 414, 35
answer `UNKNOWN` before the walk (callbacks, constructors, assembly) and
379 walk.

Of the 379, before this change, 216 timed out or gave no answer (145
expected true, 68 false, 3 out of memory): the count the issue targets. The
957 tasks with at least one counted loop that reach the walk, before and
after:

| | before | after |
|---|---|---|
| both kinds, expected true: `TRUE` | 163 | 151 |
| both kinds, expected true: time limit or no answer | 145 | 157 |
| both kinds, expected false: time limit or no answer | 71 | 71 |
| counted loops only: `TRUE` | 573 | 573 |

The one task gained is `termination-crafted-lit/PodelskiRybalchenko-LICS2004-Fig1`
(`TRUE` in 0.3 s, out of memory before): its outer loop counts `x` down, and
the inner doubling loop unwinds within 31 from any `x`. The 13 tasks lost
are uthash tasks that took 55 to 60 s before. Run again at 240 s, both
binaries answer them in the same time (61 to 68 s), so they were at the
limit, not slowed. No task expected false became `TRUE`. Some product-lines
tasks went from about 1 s to 3 to 4 s, with the same answer.

## Why the gain is small

Of the 157 expected-true tasks with both kinds of loop still unsolved, 80
are uthash and 28 array-memsafety. In almost all of them the obstacle is a
loop SCEV cannot count (a walk down a linked list, a search through a
string), which the walk still has to unwind, not the counted loops. Where a
counted loop does reach the bound, `anyIteration` often gives up: in 42 of
the 157, 37 for a write it cannot place (a heap object, a pointer argument
or one loaded from memory), 6 for a pointer phi, 1 for an object that may
hold pointers. A global read through a constant `getelementptr` expression
also counts as a captured address in `provenanceCaptured`, so
`holdsNoPointers` rejects it (found writing the tests, which use a local
array for that reason).

## Not done

- Havoc of heap objects and of objects reached through pointer arguments,
  which the write analysis cannot place today; pointer phis (#376) and a
  havoc that keeps provenance (#377), the transition relation's own
  follow-ups. These would let more counted loops be walked this way.
- Treating a constant `getelementptr` expression that only feeds loads and
  stores as no capture in `provenanceCaptured`, as `exposed` already does.
- The loops SCEV cannot count are the main obstacle; counting loops whose
  exit reads memory (#360) and non-termination (#39) address them.

Follow-up issues: #916, #917.
