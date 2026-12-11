# Inline asm that calls or jumps into the program

Recorded 2026-12-10.

Issue #1400. The walker models an inline asm that ir leaves in place by
unknown register outputs and nothing else. An asm can run code of the
program, though, and then the verdict was wrong. On main (f097650d), each of
these programs fails when run (abort in `reach_error`, UBSan null store,
UBSan signed overflow) and each was `VERIFICATION SUCCESSFUL` / `TRUE`:

| asm | callee does | property |
| --- | --- | --- |
| `call fail` | `reach_error()` | unreach-call |
| `jmp fail` | `reach_error()` | unreach-call |
| `call *%0`, operand `fail` | `reach_error()` | unreach-call |
| `call entry_point`, a label of another asm | goes on to `reach_error()` | unreach-call |
| `call bad` | `*p = 1` with `p` null | valid-memsafety |
| `call grow` | `big + 1` at `INT_MAX` | no-overflow |

With a `memory` clobber the walker already refused them (`inline asm that
may write memory`), which is why the usual way to write such a call did not
show it. ir also pruned the callee, which only the asm's text names, so the
no-overflow run ended in "No overflow check is left".

## Decision: refuse, do not walk

Walking the call would need the calling convention of an asm the compiler
knows nothing about (which registers hold arguments, what the callee
clobbers, the stack it runs on), and a jump has none. So ir marks the asm
and the walker refuses it when reached (`unsupported: inline asm that may
call or jump into the program at ...`, UNKNOWN). An asm is marked when

- an operand names a function the module defines, in any instruction (a
  call, a jump, or an address taken for later), or a symbol another asm of
  the module, or its module-level asm, may define (`ir::asmDefinedSymbols`:
  a named label, an assignment, any name in a directive other than the
  section and data ones). The mnemonic, a prefix, registers and operand
  references (`$0`, `${0:c}`) are not names;
- or it returns (`ret`, `lret`, `iret`), or calls or jumps to anything but
  one plain name: through a register, memory or an operand. In Intel syntax
  a plain name may be a register, so every call and jump counts. The
  paravirt call ir models as a call to an unknown function (`callsOutside`)
  is not marked.

A call or jump to a name the program does not define stays as it was: a
routine outside the program, unknown register outputs.

The mark is set after `lowerInlineAsm`, on what it leaves, but the symbols
asms define are collected before it: it drops an asm that holds only a
label as one that runs nothing. This rests on #1399's pruning change, which
keeps every global an asm names and every function whose asm may define a
symbol, so this is stacked on it. The termination proof refuses at the
mark too: with #1399 alone, a `call spin` whose label is all another asm
holds was still proved, since that asm was gone before the proof looked.

`.short`, `.int`, `.skip` and `.p2align` join the directives that define
nothing; without `.short` the kernel's paravirt asm counted as defining
every name in it.

## Effect on the driver tasks

None of the 33 tasks of #1368 has a marked asm. The rule can turn other
tasks from an answer to UNKNOWN where an asm calls through a register or an
operand; that was not swept here.

## Not done

- Dialect alternatives in one string (`{att|intel}`) are not parsed; their
  names are not seen.
- A sweep of the LDV categories for verdicts that change.

## Update, same day: what the scan cannot read is a transfer (#1444)

A review found spellings the scan let through, each a wrong SUCCESSFUL:
`notrack call *%rax`, `CALL *%0`, `.byte 0xff, 0xd0`, `{call *%0|call %0}`,
`.intel_syntax` with `call rax`, `jz %P0` to a function given as an integer,
and a call inside `.pushsection .text`, which ir erased with the block. The
scan now looks for a transfer at every word of a statement, in any case of
letters; counts every conditional jump, loop and `xbegin` whose target is not
a numeric label of the same asm as one, and a `jmp 1b` to another asm's label
too; and refuses what it cannot read: Intel syntax, a choice of dialects, a
comment, a macro, and any directive that makes bytes where the asm stands. A
section named `.text`, under it, or the function's own is code that runs in
place, for the scan and for `inlineInstructions`, which also ends a statement
at a carriage return now. One test per spelling, each aborting or looping
when run.

A second review found one more: a function declared `asm("\\001zzz")` is `\\1zzz` in the IR, so `call zzz` named nothing the scan knew. `ir::asmSymbol` looks a name up both ways, for the scan, the pruning and the termination check (asm_call_renamed_false.c).
