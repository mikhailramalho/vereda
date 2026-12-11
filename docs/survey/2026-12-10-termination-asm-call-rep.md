# Termination past asm calls outside the program and repeated string instructions

Recorded 2026-12-10.

Issue #1388, after #1374 (`2026-12-10-termination-inline-asm.md`): six driver
tasks still ended in `UNKNOWN: inline assembly`, at `call __get_user_N` or
`call __put_user_N` (3), `rep; insl` (1) and gsmi's `jc 1b` and `loop 1b`
spins (2).

## What is sound, and what the walker makes unsound

For the proof alone both are simple. A repeated string instruction takes one
from the count register at each step and stops at zero, so it ends after at
most 2^64 steps (a fault ends the run). A `call` to a symbol the program
does not define is a call to a bodyless function: by SV-COMP's definition
it returns or blocks, and a blocked run has no infinite computation of the
program, so TRUE stays right; it may call a function whose address the
program takes, which is the existing refusal for bodyless functions.

The limit is the walk that follows when SCEV does not bound every loop. The
walker gives an asm's register outputs unknown values and keeps memory as it
is, unless the asm has an indirect output or a `memory` clobber, which it
refuses. So an asm that writes memory without saying so would let the walk
prove a loop with stale memory:

- `rep ins`, `rep movs` and `rep stos` write memory. The kernel's `insl`
  (3.4 headers) has no `memory` clobber. These pass only where the asm says
  it writes memory.
- A routine outside the program may write through what it is given, as the
  walker has it for a bodyless function (it makes the objects its pointer
  arguments point to unknown). An asm call passes only where the asm says
  it writes memory, except to the x86 kernel's `__get_user_1`, `_2`, `_4`,
  `_8` and `_X`, which read user memory into registers, write no memory and
  call nothing of the program. `__put_user_N` writes through the pointer in
  `cx` and has no `memory` clobber, so it stays refused.
- `outs`, `lods`, `cmps` and `scas` write no memory and pass, alone or
  repeated.

The constraint test is the one #1393 names `ir::registerOnlyAsm`; it is
written out here so that this does not wait for #1393.

## A hole found on the way: ir dropped what an asm calls

`call spin`, with `spin` a function of the program that loops for ever, was
proved at first: ir's pruning of what the entry does not reach had removed
`spin`, which only the asm's text names, so the symbol looked undefined.
ir now keeps every global an inline asm names in its text, and a symbol the
module defines is refused.

Review found the same hole one step further: the symbol may be a label of
another inline asm, in a function nothing calls
(`.globl spin ; spin: jmp spin`), which ir pruned as well. ir now also keeps
every function with an asm that may define a symbol (a named label, an
assignment, or a directive other than the section and data ones of the
kernel's idioms; `ir::asmMayDefineSymbol`), and no asm call passes while the
module has such an asm or module-level asm.

The walker has the same view of such an asm under every other property
(register outputs unknown, the callee not run). That is not changed here.

## Result on the six tasks

60 s, 4 GB, loaded machine.

| task | expected | before | after |
| --- | --- | --- | --- |
| mdc800 (43_1a) | true | inline assembly | TRUE, from the walk |
| mousedev (32_7) | false | inline assembly | UNKNOWN: call to `__vereda_unknown_target` (#1369) |
| f71808e_wdt (43_1a) | true | inline assembly (`__get_user_1`) | inline assembly (`__put_user_4`) |
| qlogicfas408 (43_1a) | false | inline assembly (`rep; insl`) | the same: no `memory` clobber |
| gsmi (32_1, 43_1a) | true | inline assembly (`jc 1b`, `loop 1b`) | the same, as it should be |

## Not done

- `__put_user_N`, `rep ins` without a `memory` clobber, and any asm call to
  another routine: they need the walker to make what the asm may write
  unknown (the objects its pointer inputs point to), as it does for a
  bodyless function. With that, the constraint test here can go.
- The walker runs nothing for an asm `call` to a function the program
  defines, under any property.

Update, same day (#1444): merged with main after #1393, whose `ir::registerOnlyAsm` is the walker's form of the memory-write test used here. The call rule reads the text as written: a prefix, capitals, a directive or a comment before `call` is refused, as any statement outside its list is.

## Review fixes

Three programs got a wrong TRUE through this change. An asm that passed
`spin` to `atexit` by name in its text (`mov spin@GOTPCREL(%rip), %rdi`)
left no IR use, so the proof saw no address taken: a defined function named
in any asm text now counts as one. A `call __start_spin` passed although the
linker points it at a section an asm filled with `jmp .`: calls to
`__start_` and `__stop_` symbols are refused. `getcontext` and `setcontext`
called from asm, and from C as well, which main also got wrong, resume like
`setjmp` and `longjmp`: they count as jumps now. mdc800 stays TRUE.

An asm in an unreached function that adds `spin` to `.init_array` still
gives a wrong TRUE, on main too: ir lowers an asm with only a section entry
to nothing before anything keeps it.
