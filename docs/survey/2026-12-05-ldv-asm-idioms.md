# Per-cpu writes, paravirt calls and btc in LDV inline asm

Recorded 2026-12-05.

Issue #300 named the asm idioms `2026-11-24-inline-asm.md` left refused:
per-cpu writes, paravirt calls and `btc`. Measured again on main (51ac7722)
over the 2,314 LDV unreach-call tasks of SV-Benchmarks 55691fce
(SoftwareSystems-DeviceDriversLinux64.set), each with its own source: in the
IR `--dump-ir-only` prints, the asm calls the walker refuses (an indirect
output or a "memory" clobber), by idiom (sources that hold at least one,
then calls):

| idiom | before | after |
|---|---|---|
| paravirt call, `call *%c2` through `pv_irq_ops` and the like | 564, 919 | 0 |
| per-cpu write, `addl %1, %gs:%P0`, `incl`, `decl`, `movb` | 294, 702 | 2, 4 |
| `lock; btc` (change_bit) | 13, 13 | 0 |
| others | 48, 96 | 48, 96 |
| any | 725, 1,730 | 49, 100 |

The same 725 tasks, 30 s each, main against this change:

| verdict | before | after |
|---|---|---|
| UNKNOWN at an asm that may write memory | 156 | 8 |
| UNKNOWN at llvm.returnaddress | 0 | 5 |
| timeout | 565 | 707 |
| FAILED (all expected) | 2 | 3 |
| SUCCESSFUL (expected) | 1 | 1 |
| UNKNOWN at an alias | 1 | 1 |

Of the 156, 96 stopped at a paravirt call (89 in `arch_local_save_flags`),
54 at a per-cpu add or dec (`__preempt_count_add`, `dev_put`) and 6 at
others. After, 142 time out, 5 stop at llvm.returnaddress and one
(fore_200e) is now FAILED, as expected. The 8 left are 2 alternatives
(`copy_user_generic`), 2 port reads (`inl`), a hypercall, `clflush`,
`outb` and `ip_fast_csum`, each with a "memory" clobber.

What each does now, in `ir`:

A per-cpu write addresses the variable `%gs:` relative, that is this CPU's
copy; with one CPU that is the variable itself, so `%gs:` is dropped and the
asm is a kernel atomic as before (`incl`, `decl`, `addl` an atomicrmw; a
`mov`, this_cpu_write, an exchange whose result goes unused). A per-cpu read
still gives any value, as it did: making it read the variable would be
exact only if nothing outside the program wrote the CPU's copy, which an
interrupt does. The 4 calls left are `movb` of a bool whose CIL value is an
i32, a type the atomics refuse.

A paravirt call, `call *%cN` with operand N a constant address into a global
the program declares without defining (`pv_irq_ops`, `pv_cpu_ops`,
`pv_mmu_ops`), calls a function the program does not have. It becomes a call
to `__vereda_unknown_target`, as an indirect call that matches no function
does in `lowerCalls`, given the asm's inputs: the walker havocs what any
unknown call may write (externs, memory outside the program, what the
arguments reach) and warns of a call through a pointer to no function. The
asm stays for its register outputs, without its "memory" clobber, so they
get nondet values. Where the program defines the global, the call stays
refused, as its target would be what the program stored there; no source
measured here calls through one it defines.

`btc` flips the bit as `bts` sets and `btr` clears it, an atomicrmw xor, in
the three shapes the table has for those.

Rejected: dropping `%gs:` everywhere, which turns `movl %gs:%1,%0` reads
with an "m" operand into the MMIO read rule (a volatile load, then any
value); the result is the same nondet value with an extra load, so the
strip stays in the atomics. Havocking all of memory for a paravirt call's
"memory" clobber, as GCC's contract allows: the clobber is there because the
asm calls a C function, which writes what any unknown call writes.

The per-cpu `movb` with an i32 value, the asm with "memory" clobbers above,
and the pointer `cmpxchg` (`={ax},=*m,r,0,*m` on an i64 slot holding a
pointer, 4 sources) remain.

Follow-up issues: #910, #911, #912, #913.
