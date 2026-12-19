# Kernel device I/O and current-task asm in threaded programs

All 23 LDV
YAML task/property pairs were run using their property files and ILP32 data
model, incremental BMC and k-induction, with 120 seconds per pair and at most
six verifier processes. All 23 originally refused the listed asm; none already
answered on main.

Port input is a fresh nondeterministic register value at each execution. Port
output has no effect on program memory. Neither creates an SC event. Recognition
checks the original ATT spelling, register constraints and operand types; extra
instructions, altered constraints and memory clobbers remain refused.

The supported MMIO mov forms become volatile loads and stores. They retain
normal memory checks and participate as reads and writes in the SC ledger. The
SPI harness sets the controller base from devm_ioremap_resource, whose definition
returns ldv_malloc(0UL). This is an allocation-backed program pointer, not an
opaque device token; the zero allocation size does not justify treating accesses
as nondeterministic register operations. Offsets are added by the driver.

The gs-relative current_task load becomes the address of an address-exposed TLS
object of the complete task_struct type. Existing TLS cloning gives each thread
a distinct object and preserves identity and writes within a thread. Its initial
bytes are nondeterministic. No kernel scheduler-state invariants are invented.
An incomplete task type is explicitly refused. The USB tasks store this pointer
in wait-queue entries, exchange task->state, and read task->stack to inspect
thread-info flags. Nested pointer contents remain unconstrained initial state.

The SPI task also contains sfence with a memory clobber. The early scan now
admits the exact mfence/lfence/sfence forms already removed by lowering: under SC
they add no ordering beyond the SC ledger.

## Task/property results

Task names below omit the common linux-3.14--drivers-- prefix and .ko.cil.yml suffix.

| Task | Property | Before | After |
| --- | --- | --- | --- |
| net--irda--nsc-ircc-drvdata-uninit | valid-memsafety | UNKNOWN: asm inb | timeout (120 s) |
| net--irda--nsc-ircc-netdevpriv-deref | valid-memsafety | UNKNOWN: asm inb | timeout (120 s) |
| net--irda--nsc-ircc-pm-uninit | valid-memsafety | UNKNOWN: asm inb | timeout (120 s) |
| net--irda--nsc-ircc-skb-uninit | valid-memsafety | UNKNOWN: asm inb | timeout (120 s) |
| net--irda--nsc-ircc | unreach-call | UNKNOWN: asm inb | out of memory (8 GiB) |
| net--irda--nsc-ircc | valid-memsafety | UNKNOWN: asm inb | timeout (120 s) |
| net--irda--nsc-ircc | no-overflow | UNKNOWN: asm inb | out of memory (8 GiB) |
| net--irda--nsc-ircc | no-data-race | UNKNOWN: asm inb | timeout (120 s) |
| net--irda--w83977af_ir-netdevpriv-deref | valid-memsafety | UNKNOWN: asm outb | out of memory (8 GiB) |
| net--irda--w83977af_ir-skb-uninit | valid-memsafety | UNKNOWN: asm outb | out of memory (8 GiB) |
| net--irda--w83977af_ir | unreach-call | UNKNOWN: asm outb | out of memory (8 GiB) |
| net--irda--w83977af_ir | valid-memsafety | UNKNOWN: asm outb | out of memory (8 GiB) |
| net--irda--w83977af_ir | no-overflow | UNKNOWN: asm outb | out of memory (8 GiB) |
| net--irda--w83977af_ir | no-data-race | UNKNOWN: asm outb | out of memory (8 GiB) |
| spi--spi-tegra20-slink | unreach-call | UNKNOWN: asm readl | out of memory (8 GiB) |
| spi--spi-tegra20-slink | valid-memsafety | UNKNOWN: asm readl | out of memory (8 GiB) |
| spi--spi-tegra20-slink | no-overflow | UNKNOWN: asm readl | out of memory (8 GiB) |
| spi--spi-tegra20-slink | no-data-race | UNKNOWN: asm readl | out of memory (8 GiB) |
| usb--misc--adutux-file_ops-uninit | valid-memsafety | UNKNOWN: asm get_current | UNKNOWN: xchgq asm in adu_read |
| usb--misc--adutux | unreach-call | UNKNOWN: asm get_current | UNKNOWN: xchgq asm in adu_read |
| usb--misc--adutux | valid-memsafety | UNKNOWN: asm get_current | UNKNOWN: xchgq asm in adu_read |
| usb--misc--adutux | no-overflow | UNKNOWN: asm get_current | UNKNOWN: xchgq asm in adu_read |
| usb--misc--adutux | no-data-race | UNKNOWN: asm get_current | UNKNOWN: xchgq asm in adu_read |

After the change, 6 pairs time out and 12 run out of memory at 120 s; the 5 adutux
pairs stop at an `xchgq` asm in `adu_read`, a form this change does not lower.
None gives a wrong verdict.

## Regressions and native checks

Each new thread_kernel test has LP64 and ILP32 runs. Safe and false twins cover
port memory effects, MMIO values, MMIO SC races, task identity and state isolation,
and hardware fences. MMIO tests exercise b/w/l and, on LP64, q widths, as well as
register-address loads. All new sources compile with clang ASan+UBSan at both
data-model widths. Native LP64 MMIO and fence safe tests return zero, and their
reach-error twins abort. Native race runs complete, but ASan/UBSan cannot diagnose
data races. Port instructions require I/O privileges and gs task access requires
a kernel per-CPU environment, so those native executions are not defined here.
ILP32 sanitizer executables were not run: the clang used lacks a 32-bit ASan
runtime.

The existing asm_mmio test now checks the loaded value. The contrary assertion
and comment in asm_mmio_false were corrected to reflect program-memory access.
Both also agree with native sanitizer runs using definitions of their verifier
builtins.

All 667 Vereda tests matching asm, thread, kernel, mmio, tls or race pass.

Follow-up issues: none

## Dereference checks on lowered asm accesses (#2225)

The dereference checks were made before lowerInlineAsm, so the loads, stores and
atomics it makes for an `"m"` operand or an address register had none: a
sequential read or write through a freed or null pointer in such an asm verified
TRUE. lowerInlineAsm now returns the instructions it makes, and
checkDereferences runs over just those, giving each access the check a C
access gets; the settling after InstCombine treats them as the rest.

| Program (valid-memsafety) | Before, -m64 / -m32 | After, -m64 / -m32 |
|---|---|---|
| readl, address register, freed object | TRUE / TRUE | FALSE_DEREF / FALSE_DEREF |
| readl, address register, freed object, value used | TRUE / TRUE | FALSE_DEREF / FALSE_DEREF |
| readl, `"m"` operand, freed object | TRUE / TRUE | FALSE_DEREF / FALSE_DEREF |
| writel, `"m"` operand, freed object | TRUE / TRUE | FALSE_DEREF / FALSE_DEREF |
| readb, `"m"` operand, null pointer | TRUE / TRUE | FALSE_DEREF / FALSE_DEREF |
| live twins, heap and stack, in bounds | not run | TRUE / TRUE |

asm_atomic_outside_pointer now tests the nondet `current` pointer for null
before its `xchg`, which gets the null check a C store through it already got.
