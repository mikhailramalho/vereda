# The current-task asm without a sized task_struct

The lowering of `movq %gs:current_task,%0` added on 2026-12-18 makes the asm
return the address of a thread-local object of type `struct task_struct`. When
the module has no sized type of that name it refused the program. Clang emits a
struct type only where the code uses it by value or through a field access, so
a driver that only stores, passes and compares the task pointer has no such
type in its IR, even when its source defines the struct. Before that lowering
these programs were sequential and the asm was an ordinary register-only one:
its pointer output is a fresh value at each call, with no memory effect.

The nightly k-induction run of 2026-12-19 (60 s) lost 25 DeviceDriversLinux64
task/property pairs it had answered correctly the day before (21 unreach-call,
3 termination, 1 valid-memsafety), all ending `current_task requires a complete
task_struct type`. None of them creates a thread, and none has the type in its
IR.

## Rule

The asm becomes the per-thread object only when a sized `struct.task_struct`
exists. Otherwise it is left as it was before: a register-only asm whose result
is a fresh pointer. This is sound for any program, sequential or threaded. With
no sized type, no load, store or field address in the program has the task's
type, so the program can only pass the pointer around or reach memory through
casts. A fresh pointer at each call covers whatever task the kernel would
return; it gives up only the guarantee that two calls return the same pointer,
so a comparison of two results may go either way.
An object of an invented size would instead raise false bounds errors under
memory safety for an access through a cast. The threaded behaviour with a
complete type is unchanged, and the dereference checks over asm-lowered
accesses are untouched: a fresh asm result is no lowered access.

## Results

The 30 pairs of the lost list refused in the nightly run were run again with
incremental BMC and k-induction at 120 s:

| Pairs | Expected | 2026-12-18 | Before | After |
|---|---|---|---|---|
| 17 unreach-call | true | true | UNKNOWN | TRUE |
| 4 unreach-call | false | false | UNKNOWN | FALSE_REACH |
| 3 termination | true | true | UNKNOWN | TRUE |
| 1 valid-memsafety | false(valid-deref) | false(valid-deref) | UNKNOWN | FALSE_DEREF |
| 4 termination | false | timeout | UNKNOWN | timeout |
| 1 termination | false | unknown | UNKNOWN | UNKNOWN |

All 25 pairs answered on 2026-12-18 give the same answer again; the other five
give what they gave then.

`tests/vereda/kernel_current_opaque.c` and its FALSE twin read the current
task in a sequential program that declares but never defines `struct
task_struct`; before the change both ended UNKNOWN. The Vereda tests matching
kernel, current, mmio, asm and thread_kernel (293) and the imported ldv and
kernel tests pass.

Follow-up issues: none
