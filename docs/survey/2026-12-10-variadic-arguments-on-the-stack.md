# Variadic arguments on the stack at x86-64

Fixes #1395, a follow-up of #1385. Reading a variadic argument the call did
not pass is undefined (C17 7.16.1.1p2; for the printf family 7.21.6.1p2).
Vereda reported it under `-m32` and not under `-m64`.

## Before

Clang lowers `va_arg` itself. For an `int` on x86-64 it loads `gp_offset`
from the `va_list`; at 40 or less the argument is at `reg_save_area +
gp_offset`, otherwise at `overflow_arg_area`. A `double` does the same with
`fp_offset` and 160. The walker's `passVarArgs` laid a call's arguments out
as the ABI does: a register save area of 176 bytes and a stack area as large
as the arguments left for it. A missing `int`, pointer or `double` was read
inside the 176 bytes, whatever the call passed. Only arguments on the stack
(a `long double`, or those after the registers ran out) were bounded, and
on i386 all of them are.

## Rule

On x86-64 the registers are now counted for the named arguments only.
Every variadic argument goes on the stack area, in the order passed, with
the slots and alignments stack arguments already had, and `va_start` writes
`gp_offset = 48` and `fp_offset = 176`, a save area used up, with a null
`reg_save_area`. Clang's code then reads each argument from the stack, whose
area ends with the last one passed, so a missing argument is an array
bounds violation as on i386. A `va_list` passed on to `vsprintf` carries the
stack pointer and needs nothing more.

Where an argument lives cannot be told through `va_arg`. Clang reads a
struct of two registers from the stack as one object; the call passes its
two halves one after the other, 8 bytes each, which is the struct's layout
(`variadic_all_passed.c`). A program that reads `gp_offset` or `fp_offset`
itself, outside the C standard, now sees 48 and 176.

## Not adopted

Sizing the save area by what the call passed: one pointer serves the
general slots at 0..48 and the SSE slots at 48..176, so the unreadable
bytes would be a hole inside one object, which `src/memory` cannot express
without validity per byte.

## Limits

`printf` and `fprintf` have no body and the walker does not read their
arguments, so a missing one is reported at neither width; `sprintf`,
`snprintf`, `vsprintf` and `asprintf` read theirs through the model. The
`%f` tests need #1394, merged into this branch. ASan and UBSan do not
report a missing variadic argument.

Each variadic call makes one object less. Walk time on variadic-heavy
tasks is not measured.
