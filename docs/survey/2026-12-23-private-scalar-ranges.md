# Ranges for every private scalar

Follows the scalar reachability proof of 2026-12-17, which excludes
`reach_error` before any walk or solver runs. That version followed one
written global at a time, with constants only, and stopped at `va_start`.

## What stopped it

After the witness fix (#2588), and with variadic callees admitted, 1,076 of
the 2,110 Linux driver tasks with an expected TRUE unreach-call answer were
still open. Every reason was counted, not only the first:

| Reason | Tasks |
| --- | ---: |
| None once every private scalar is followed | 355 |
| Also a call the proof refused but can pass | 413 |
| The error stays reachable when paths are joined | 300 |
| No result in 20 s | 8 |

Of the 413, 299 need the call marked as an unmodelled format conversion.

## Method

A private scalar is an integer global whose every use is a direct, whole load
or store in the program, which no asm names. The analysis keeps one range for
each at each point of the program, and one range per integer register over all
its evaluations. It joins over all paths and callers. Arithmetic and
comparisons use the shared range code. After 8 growing joins a range goes to
its unsigned extrema, after 16 to every value.

A call joins its arguments and scalars at the callee's entry. After it, a
scalar the callee or anything it calls may store has its joined value at the
callee's returns; any other scalar keeps the caller's value.

A branch narrows a scalar when the register it tests, or an operand of the
tested comparison, holds the scalar's present value: it was loaded or stored
in the same straight run of code, with no store of the scalar since.

## Why it is sound

The ranges are accepted only after a visit of every reached point, with the
final values, changes nothing. Each step then holds on those values, so by
induction over an execution every value met lies in its range, and
`reach_error` is not called.

The first version relied on a work queue alone and gave a wrong TRUE. A branch
narrowed a scalar through a comparison from an earlier block. When an operand
of the comparison grew in a later call, only the comparison was visited again,
its result was already unknown, and the branch kept the old range. The
`reachability_late_operand` tests hold that program and three variants.

- A callee without a body may write what its arguments reach and the globals
  the program only declares, as in the walker. The address of a private scalar
  is in neither. Its result is any value.
- `va_start`, `va_copy` and `va_end` write a `va_list`, which is no private
  scalar. What a callee reads through one is any value.
- An unknown conversion may write its buffer and the objects its arguments
  name. The walker gives up there because it cannot say what the buffer holds.
  This proof says nothing about the buffer.
- Asm with a memory clobber that does not name a scalar leaves it alone, which
  is the walker's rule. The inductive step is stricter.
- The proof stops at threads, registration of signal handlers or
  printf conversions, `fork`, jumps
  between frames, a call through an unresolved pointer, asm that may enter the
  program, and a program function passed directly to a callee without a body.

## Measurements

All 2,302 driver tasks with an unreach-call answer, proof step only, 8 GB,
eight at a time. The first two rows used a 20 s limit, the last 60 s; seven of
its proofs took 13 to 39 s.

| | TRUE proved of 2,110 | FALSE proved of 192 |
| --- | ---: | ---: |
| With #2588 | 1,031 | 0 |
| Variadic callees admitted | 1,035 | 0 |
| Every private scalar | 1,804 | 0 |

No proof was lost. The last full run on main had not solved 787 of the 1,804.
The final visit of every point removed none of the proofs and took the total
for the 1,797 tasks proved both before and after it from 708 s to 869 s
(single runs under varying load).

The same step proved none of 4,209 other tasks with an expected FALSE
unreach-call answer, from every folder, with task files up to 400 KB.

On 604 other reachability tasks, at most 8 per folder, the step and the IR
preparation before it took 204 s before and 218 s after, best of two, measured
before the final visit was added. The worst case went from 8.0 to 11.0 s.

## Limits

- The 300 tasks with joined paths need a lock state or a counter kept apart
  per path or caller. Ranges per caller are not tried.
- A call to a body the program lacks is taken not to run a callback it could
  reach through a struct, a select, an integer or a global. Main already
  assumes this, but the proof now applies it to some programs where main gave
  up with UNKNOWN, such as endless loops that register a local struct of
  callbacks.
- `--no-scalar-reachability` turns the proof off. Tests written for
  k-induction, asm and witnesses use it, since this proof now answers their
  programs first.
- A program that k-induction used to prove may now get a witness with fewer
  loop invariants.
- Three false programs get SUCCESSFUL from k-induction, before and after this
  change: a handler set by `signal` or by `sigaction` and run by `raise`
  (#2558), and a function without a body that calls back a function it was
  given.
