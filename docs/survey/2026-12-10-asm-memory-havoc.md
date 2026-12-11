# Inline asm that writes memory: unknown, not refused

Recorded 2026-12-10.

Issue #1370: 13 driver tasks (12 unreach-call, 1 valid-memsafety) ended in
`UNKNOWN: unsupported: inline asm that may write memory`. The walker refused
an asm with an indirect output (`=*m`) or a `memory` clobber, since nothing
made memory unknown for it.

## Decision

No list of mnemonics. What an asm may do to control flow is #1421's
(`refuseAsmTransfers`); what is left runs to its end. What it writes follows
from its constraints, as GCC's contract has it:

- An indirect output is written: the object its pointer points into becomes
  unknown (`havocCall`, without following stored pointers).
- A `memory` clobber makes the asm a bodyless call given its pointer
  operands: the objects they point into, the globals the program declares
  without defining, memory outside the program, and what pointers stored in
  any of them reach, become unknown; so does each global the asm's text
  names, which a call cannot name.
- An asm with neither writes no memory, as before.

Under memory-safety checking (`accessChecked()`, which the default checks
turn on too) such an asm stays refused. Making an object unknown does not
check that the write is inside a live object, and only the asm's text gives
the write's address and size, so a write past an object or into a freed one
would go unseen and the answer could be a wrong TRUE.

## Not adopted: every global unknown under a `memory` clobber

The first version made every global that is not constant unknown. On
vmw_balloon (32_1, expected true) that answered FALSE: `inl (%dx)`, the
VMware backdoor call, has the clobber and no pointer, and with it the LDV
model's own state became unknown, so `ldv_blast_assert` was reached. An asm
has no way to an object but its operands, the names in its text and what is
outside the program, so that is what it may write. This is the model a
bodyless call already has; like it, an asm given an address as an integer is
not followed to the object.

Codex's earlier attempt (not committed) added a list of allowed mnemonics in
the walker and turned four existing tests to UNKNOWN; with control transfers
refused in ir the list is not needed.

## Constant operands in the text

Two tasks stopped at #1421's refusal though their asm leaves the program:
`call __get_user_%P3` (sg), `call hypercall_page+%c3` (xen-pciback) and
`call %P4` with `&copy_user_generic_unrolled` (sg). The name was read with
the operand still in it, so it was no plain name. `ir::asmText` now reads a
constant operand as its value, an integer or a global's name, before the
transfer check and the pruning's keep-alive look at the text. A call it then
names to a function the program defines is refused as before
(asm_call_constant_name_false.c, asm_call_constant_function_false.c).

## Result on the 13 tasks

60 s, 4 GB, `--incremental-bmc --k-induction`, loaded main machine.

| before | after | tasks |
| --- | --- | --- |
| UNKNOWN: may write memory | timeout, past the asm | 9 |
| UNKNOWN: may call or jump into the program (#1421) | timeout, past the asm | 2 (sg, xen-pciback 4.2) |
| timeout | timeout | 2 (skd, xen-pciback memsafety) |

No task has a verdict yet, so none contradicts its expected one; 60 s on
this machine say little, and the two vmw_balloon tasks were still unrolling
(k = 11 and 9) at 400 s. The memory-safety task never reached its asm within
the limit, before or after.

## Not done

- A write through an indirect output under memory-safety checking could be
  checked as a store of the operand's type; a `memory` clobber cannot.
- The 11 tasks now past their asm time out; what holds each one is not
  looked at here.

## Update, same day: an address given as an integer (#1444)

A review found one more way to an object: `movl $1, (%0)` with
`"r"((uintptr_t)&g)` and a `memory` clobber wrote `g`, which stayed known, a
wrong SUCCESSFUL. Under the clobber an asm with an integer operand as wide
as a pointer that is not a plain constant is now refused, as it was before
this change; a constant integer is an address outside the program, which is
made unknown already. Making every object whose address the program took
unknown would keep an answer, but nothing in the walker says which those
are. An asm goto is refused here as in `ir::registerOnlyAsm` (#1393).

Of the 13 tasks, 60 s again: two that ran past their asm to a timeout are
refused once more, neither with a verdict before. sg stops at put_user's
`.byte 0x66,0x66,0x90`, the three-byte nop the kernel patches to `stac`,
which the transfer scan counts as bytes it cannot read; xen-pciback (4.2)
stops at its hypercall, which has the clobber and integer arguments. The
other 11 are as before (10 timeouts, one out of memory at 4 GB).
