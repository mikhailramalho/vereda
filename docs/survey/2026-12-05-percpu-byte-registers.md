# Per-CPU byte register printing

Issue: #926. Base: `25febe36d7aedef77d4ed599212eefa073e4e3b8`.

A per-CPU movb can consume a wide LLVM integer when its template explicitly
prints the low byte of a register. The old type check required that input
to be i8, so native-valid q/register input forms were UNKNOWN. The new
exception truncates the input to i8 after validating its printing details,
then uses the existing sequentially consistent byte exchange lowering and
one-CPU per-CPU-variable abstraction.

Recognition requires the exact normalized pre-segment-removal form
`mov $1,%gs:$0`, precisely one active
operand modifier (operand 1, b), no active LOCK prefix, and an i8 memory
view. Inputs must be i16, i32 or i64, no wider than the target x86 ISA's
GPR width. The existing read/write memory-operand constraint shape is
retained. Register-only q is accepted on x86-32; q and r on x86-64. Pointer
inputs, other memory widths and additional modifiers remain unsupported.
The type exception does not add general pointer/integer reinterpretation
or widen other atomic instruction shapes.

An explicit byte register also determines the width of an unsized mov.
Both spellings are supported; the mnemonic need not repeat the byte suffix.
The review checks both spellings natively and in Vereda at 32 and 64 bits.
Their false controls share the positive fixture instead of copying its body.

The normalizer now records the original active operand modifiers before
erasing them, plus whether an active LOCK prefix was dropped. A standalone
LOCK statement is recorded before the empty-statement exit. Labels remain
supported, and ignored sections contribute neither modifiers nor LOCK
state. Existing normalized instruction text and width rules are retained;
only the new promoted-register gate uses these extra printing details.

## Native register-class evidence

GCC's [operand-printing reference][modifiers] distinguishes the low byte b
modifier from high-byte h and full-register k. Its [constraint
reference][constraints] restricts q to the traditional byte-capable registers on
32-bit x86 and permits any integer register on 64-bit x86. Native LLVM
23.1.6 controls verify the forms actually accepted here.

A simple r constraint happened to choose EAX on x86-32 and worked. That was
insufficient evidence for the whole class: clobbering AX/BX/CX/DX forces
SI/DI, and LLVM emits %sil, rejected as available only in 64-bit mode.
The final gate therefore uses q alone in 32-bit mode. Native q/r inputs
of 16, 32 and 64 bits pass on LP64; q inputs of 16 and 32 bits pass on ILP32.

Native controls build with -O0, -fno-pie, -no-pie and -fno-stack-protector.
On LP64 they verify that GS base is zero and leave it unchanged. On ILP32
they save GS, temporarily load the flat DS selector only around the bare
assembly, restore GS, and verify restoration before assertions or libc
calls. These controls compare the kernel model's logical per-CPU variable
with the corresponding flat-address native object.

The positive test checks low bytes 0x34, 0xdd and 0xf0, a symbolic signed
integer's low byte (native input -2), and unchanged neighboring bytes.
The false counterpart asks for the high byte and fails on both ABIs.
Metadata contains a register modifier and valid locked ADD in an ignored
section, while the active byte store still lowers and executes correctly.

## Rejection controls and retained scope

Unmodified wide movb and a k-modified source fail native assembly. A GS
prefix on the source is also rejected; the new exception requires GS on
the memory destination. A native C i64/q input on i386 is rejected before
IR is emitted, so its defensive width-bound regression is written as raw
LLVM IR and is expected UNKNOWN, without a native-validity claim.

Some controls, including h-modified register moves and a wider
memory view, compile natively but are intentionally outside this exception.
Other IR controls cover multiple modifiers and pointer operands. Rejection
is conservative and is not described as proof that every such form is an
invalid native program.

LLVM's assembler accepts both LOCK MOVB and standalone LOCK followed by
MOVB, but execution faults with SIGILL. The new promoted-register gate
rejects both. The legacy same-typed i8 path still accepts LOCK MOVB on main
and this candidate; a separate native-backed follow-up, #942, tracks that
existing normalization gap. No broader prefix-validity rewrite is included.

The review revision integrates merged #929 and uses one checked truncation
condition for fitting qi immediates and explicitly byte-qualified registers.
It retains the standalone LOCK refusal until #946's common legality check is
available; removing it earlier would admit an invalid instruction.

The original implementation was independent of #910/PR #929's fitting
qi-immediate exception and started from main alone. The source hunks overlap when
combined, but this does not copy the qi-constant exception or stack on it.
The measurements are from independent runs. The original qi constant forms are
outside this register-only
extension. The separately requested PR #929 GS-placement review correction
has its own 2026-12-05 survey and is not part of this branch.

## Correctness and fixture revisions

The exact base is rebuilt locally with the same CMake cache and build
flags, then saved with both model bitcode files. The candidate source is
restored and rebuilt before final validation. Model bitcode is byte-identical
between these builds. The new positive and false controls under both ABIs
are UNKNOWN at base; head answers SUCCESSFUL or FAILED as intended.

The final focused selection passes 20 configurations in 1.64 s. The full
Vereda selection has 1,982 tests: 1,981 passed and one existing skip, in
123.09 s. The imported assembly/atomic selection has 43 tests: 12 passed
and 31 skipped, in 2.33 s. All builds and tests use CPUs 30-39 with at most
eight workers. Sources and binaries are frozen before timing, with no own
build or correctness test overlapping measurement.

The actual workflow default is SV-Benchmarks
`55691fcec091b80732d047a59aca1a37ac2453c8`, fetched from the official
`https://gitlab.com/sosy-lab/benchmarking/sv-benchmarks.git` remote. Its
symbolic HEAD is `033f2a20c9384f79225e98d060a7b3719d5a66e7` on 2026-12-05.
The issue's reproducer is a native source/operand-printing case rather
than a benchmark fixture. The historical 18 guardrail inputs retain
revision `f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25` and their existing flags.
All 18 actual source-file blobs match that frozen revision.
No fixture is modified and no additional solved SV-COMP task is claimed.

## Measurements

Pairs alternate base/head order by task, with three workers on CPUs 30-32,
a 200 s wall cutoff and 6,000,000,000 bytes of address space. This is a
shared-host diagnostic screen with other activity uncontrolled.

All 18 pairs complete with matching verdicts: ten FAILED and eight
SUCCESSFUL on each build. Aggregate CPU is 1,274.31 s at base and
1,279.47 s at head (ratio 1.0040). The largest paired CPU ratio is 1.0344
and RSS ratio 1.0868. There are no censored pairs, changed verdicts, or
repository time/memory regression thresholds crossed. These diagnostic
measurements do not establish a stable performance change.

| Guardrail | Base CPU s | Head CPU s | Head/base RSS |
| ---: | ---: | ---: | ---: |
| 1 | 95.93 | 93.66 | 1.0123 |
| 2 | 86.36 | 88.51 | 1.0280 |
| 3 | 89.88 | 87.62 | 1.0016 |
| 4 | 95.01 | 95.48 | 1.0127 |
| 5 | 104.96 | 104.73 | 0.9803 |
| 6 | 101.85 | 101.95 | 0.9834 |
| 7 | 99.53 | 99.61 | 1.0036 |
| 8 | 101.63 | 100.68 | 1.0066 |
| 9 | 1.37 | 1.27 | 1.0039 |
| 10 | 0.93 | 0.94 | 0.9959 |
| 11 | 111.34 | 111.79 | 1.0868 |
| 12 | 11.74 | 11.50 | 1.0377 |
| 13 | 102.86 | 105.97 | 1.0087 |
| 14 | 9.57 | 9.52 | 1.0237 |
| 15 | 83.24 | 84.00 | 0.9915 |
| 16 | 7.07 | 7.26 | 1.0401 |
| 17 | 80.56 | 81.39 | 0.9852 |
| 18 | 90.48 | 93.59 | 1.0053 |

Follow-up issues: #942.

[modifiers]: https://gcc.gnu.org/onlinedocs/gcc/Extended-Asm.html
[constraints]: https://gcc.gnu.org/onlinedocs/gcc/Machine-Constraints.html
