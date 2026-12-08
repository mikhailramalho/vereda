# Pointer checks in the inductive step (#1094)

Recorded 2026-12-07.

Without `--property unreach-call`, the front end puts `__vereda_check_*` calls
before each access the IR cannot settle. The induction call audit
(`inductionCalls`) took them for external calls and refused the step. It now
admits the eleven check helpers by name: deref, nonnull, access, alignment,
same_object, call, divisor, count_zero, memory_extent, float_cast_overflow and
free. The list is explicit so that a new helper has its effects reviewed
before the step takes it.

The walker treats these calls as any other check: a hypothesis in an assumed
iteration, a property in the checked one. They write no memory. What they read
is either havocked by `anyIteration` (mutable bytes, pointer values) or fixed
across iterations because the audit still refuses allocation, release,
realloc, stack lifetime changes and implicit argument allocation in the loop
and its callees. Object sizes and liveness therefore need no havoc.
`__vereda_check_free` only checks; the `free` after it is still refused.

Tests, at -m32 and -m64 with the default properties: `kinduction_check_index`
and `kinduction_check_callee` (a bounded nondet index into a global array
through a pointer, read in the loop and written in a callee), each safe and
false, the false ones first going out of bounds at iteration 101; and
`kinduction_check_lifetime_false`, which frees the array in a callee at
iteration 100 and must not be proved. The safe ones are proved; the false
ones stay UNKNOWN. All five run as intended natively under ASan and UBSan.

Measurement: the 16 existing `kinduction_*_safe.c` tests run without
`--property unreach-call` went from 13 proved to 14; the new one is
`kinduction_callee_slot_safe`. The vereda suite and the k-induction subset
pass.

Not done: allocation and release in the loop, which need a pre-state with
arbitrary object liveness and sizes; a direct store through a global pointer
slot, still refused as an object that may hold pointers.

Follow-up issues: #1108 (allocation and release in the step), #1109 (the global
slot store).
