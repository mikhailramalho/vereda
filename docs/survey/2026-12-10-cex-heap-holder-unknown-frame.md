# Counterexample: a heap pointer loses its holder name after an assumption (#1367)

#1367 says the counterexample printed after an incremental resume drops the
`copy = holder;` steps after a callee loop whose exit depends on a nondet
value. The steps are missing, but the resume is not the cause.

## What was measured

`tests/vereda/cex_heap_pointer_resume.c` with the loop rewritten as
`while (i < 3 && i < n)` and `__VERIFIER_assume(n >= 3)` after it (the rewrite
#1356 used for 31 other tests), on main at 8a469921:

| run | resumes | `copy = holder;` lines |
|---|---|---|
| `--max-k-step 5` (incremental, fails at bound 4) | 3 | 0 |
| `--unwind 4` (one walk) | 0 | 0 |

The two traces are the same, line for line. Three more loop shapes gave the
same answer: `while (i < n)` and `while (i < 3 && i < n)` with no assumption
print both lines in both modes, and `while (i < n)` with `assume(n == 3)`
prints neither in both modes. The line goes missing when an assumption sits
between `holder = arg` and `copy = holder`, however many walks there were.
The nondet exit matters only because the rewrite adds that assumption.

## Cause

The trace has every step. `printCounterexample` writes a heap pointer as the
earlier local that holds it, and forgets those bindings when a step belongs to
another invocation (`Step::frame`). It compared the frame of every step it
printed. Only assignments to SSA locals carry a frame. An assumption, and a
store into a variable kept in memory, have frame zero, which `trace.h`
documents as unknown. Either one between the two assignments cleared the
bindings, and with no holder to name, the heap pointer has no C expression
and its step is not printed.

## The change

The printer now compares frames only at the steps that read or add a binding
(a pointer local with a known invocation). A step with no invocation leaves the
bindings alone. A callee's pointer locals still end the caller's bindings, and
a second invocation of the same function still starts with none, so
`cex_heap_pointer_frames`, `cex_heap_pointer_recursive` and the rest of the
`cex_heap_pointer_*` tests keep their output.

Not adopted: giving assumption and memory-store steps their frame's invocation
in the walker. It fixes the same programs, but grows the diff in `walker.cpp`
and still leaves the printer treating "unknown" as "another invocation".

## Violation witnesses

`--witness` on the same two programs (with `reach_error`) gives the same
waypoints under incremental BMC and under `--unwind 4`; only the uuid and the
model's value of `n` differ. The witness has nondet returns and branches, no
assignments, and does not use the holder bindings, so nothing was lost there.

## Tests

`cex_heap_pointer_resume_nondet` is the issue's program: the callee's loop has
a nondet exit and an assumption after it, and both calls must print
`copy = holder;` after three resumes. `cex_heap_pointer_resume_main` has the
loop in main, with the assumption and a store into a global between
`holder = p` and `copy = holder`. Both fail on main and pass with the change,
in 64 and 32 bits.
