# Per-CPU byte register printing

Issue: #926.

A per-CPU `movb %b1,%gs:%0` may take a wide integer register input and
store its low byte. The lowering required an i8 input, so these native-valid
forms were UNKNOWN. They now store the truncated input through the existing
byte-store lowering, the same path #929 added for fitting `qi` immediates.

The form must normalize to `mov $1,%gs:$0` with exactly one operand modifier,
`b` on operand 1, an i8 memory side and an i16, i32 or i64 input no wider than
a register. A `q` constraint is accepted on both targets and `r` only on
x86-64: on x86-32 an `r` operand may land in SI or DI, whose byte form
(`%sil`) exists only in 64-bit mode, which a native control with AX-DX
clobbered showed. The `b` modifier fixes the width, so the unsized
`mov %b1,%gs:%0` lowers like `movb`. Pointer inputs, other memory widths,
the `h` and `k` modifiers and additional modifiers stay unsupported. LOCK
legality is left to #946's check of each prefixed instruction.

Native LLVM 23.1.6 controls (GS base zero on LP64, a flat selector loaded
around the instruction on ILP32) confirm the accepted forms store the low
byte and leave neighbouring bytes alone, and that unmodified wide `movb`, a
`k`-modified source and a GS prefix on the source do not assemble. The
positive test checks several low bytes and a symbolic one at both data
models; its false counterpart reuses it with one expected byte changed. An
i64 `q` input on i386 cannot come from C, so that width check is written as
IR.

The 18 historical guardrail tasks keep their verdicts (ten FAILED, eight
SUCCESSFUL), with aggregate CPU 1,274 s at base and 1,279 s at head on the
shared machine; no task solved in SV-COMP is claimed.

Follow-up issues: #942.
