# Termination past inline asm that falls through

Recorded 2026-12-10.

Issue #1368: 33 tasks of Termination-SoftwareSystems-DeviceDriversLinux64
ended in `VERIFICATION UNKNOWN: indirect call or inline assembly at ...`.
None of the calls was indirect. Each was an inline asm that `ir` leaves in
place: a per-CPU read (`movq %gs:${1:P},$0`, `get_current`), a port read or
write (`inb`, `inw`, `outb`), an MMIO read (`movl $1,$0`, `readl`, `readb`),
a bit test (`bt $2,$1 ; sbb $0,$0`), VMware's `inl (%dx)` and gsmi's SMI
call.

## Decision

The termination analysis refused every asm because a walk does not see what
the asm runs. For an asm that only moves data that is no reason: it runs to
its end and goes on at the next instruction, as any other instruction does.
The analysis now passes an asm call when all of these hold, and refuses the
rest as before: the target is x86 and the dialect AT&T; the call is a plain
call (no `callbr`, no `invoke`, no operand bundle, not `noreturn`, cannot
unwind); and every statement of the asm string starts with one of `mov`,
`in`, `out`, `bt`, `sbb` with a size suffix or none (`in` and `out` only
with one). A label, a directive, a prefix (`lock`, `rep`) or any other
mnemonic refuses the asm, so a jump to a label, code in another section
(an exception-table fixup) and a repeat count never pass. A string with a
control character other than a tab or a newline is refused too: the
assembler ends a statement at a carriage return, which would hide a second
statement behind the first (found in review). An instruction on
the list that faults ends the run, which is not non-termination.

This is a list of mnemonics, not the instruction normalisation `ir` uses to
lower the kernel's idioms (`inlineInstructions` in `src/ir/load.cpp`): that
one drops labels, `lock` and other sections on purpose, which is right for
matching an idiom and wrong for a refusal.

An asm that may write memory (an indirect output or a `memory` clobber;
`ir::registerOnlyAsm`, the walker's own rule) is refused too, so the proof
does not rest on the walker reaching it. That gives up a loop like
`tests/vereda/termination_asm_memory_clobber_unknown.c`, which does end, and
keeps the three tasks below. For what is left, register outputs only, the
proof takes no fact across the call:

- SCEV sees the result as an unknown value.
- The passes on the proof copy (`totalIntegerSSA`, the cell promotion, the
  helper inlining, `paths`) and the loop summaries already give up on a call
  without a known callee.
- LLVM's own passes on the copy treat the asm as a call that may write any
  memory (checked with `opt -passes=sroa,gvn,instcombine,dse`: a load is not
  forwarded across an asm call, with or without the `memory` clobber).
- The walker's repeated-state claim (`FALSE_TERMINATION`) admits only loops
  whose calls are `__VERIFIER_nondet_*` and `__VERIFIER_assume`, so an asm's
  unknown result cannot give a wrong FALSE.

When the proof fails and the walk runs, the walker gives the asm's register
outputs unknown values, or stops at `inline asm that may write memory`
(#1370).

The message is split: `inline assembly at ...` and `indirect call at ...`.

## Result on the 33 tasks

60 s, 4 GB, `--incremental-bmc --property-file termination.prp`, on the
loaded main machine (so the timeouts say little). Before: 33 UNKNOWN with
the old message. After:

| result | tasks | expected |
| --- | --- | --- |
| TRUE, from the walk | 3 (mtdoops 32_1 and 43_1a, arc-rimi) | true |
| timeout in the walk or the solver | 19 | 18 false, 1 true |
| out of memory in the solver at k = 1 | 1 (znet) | true |
| UNKNOWN: inline asm that may write memory (vmw_balloon) | 2 | false |
| UNKNOWN: call to `__vereda_unknown_target` (pcspkr) | 2 | false |
| UNKNOWN: inline assembly | 6 | 4 true, 2 false |

No verdict contradicts a task's expected one. The 6 still refused have
`call __get_user_N` (mousedev, mdc800, f71808e_wdt), `rep; insl`
(qlogicfas408) and gsmi's `stc ; outb ; 1: jc 1b` and `outb ; 1: loop 1b`
(two gsmi tasks). `jc 1b` spins until the SMI handler clears the carry flag,
so refusing it is right; `call __get_user_N` calls a kernel routine the
program does not define, and `rep` ends once `cx` is zero.

## Not done

- `call <symbol>` to a routine the program does not define, as a bodyless
  function that returns or blocks (3 tasks here with `__get_user_N`).
- `rep` string and port instructions, which end after `cx` steps but write
  memory the constraints do not show.

Update, same day (#1444): merged with main after #1393. An asm whose code is in a `.pushsection .text` block was erased by ir before this check saw it, so `1: jmp 1b` there was proved to end; #1421 now keeps such an asm (termination_asm_text_section_false.c).
