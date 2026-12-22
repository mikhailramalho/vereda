# Sharing libm arithmetic across precisions

The double and long double models for remquo, hypot and pow now share
each algorithm. The suffix selects the matching builtins. The pow
parameters still distinguish the x87 integer bit, parity limits and
scaling bounds. Float entry points that compute in double still do so.
The logf kernel now uses the same noinline conversion as acosf and cbrtf
to round only the final result in the caller's mode.

For scalbn each entry point keeps its own FENV_ACCESS pragma and exponent
packing. The shared code does the two bounded scaling steps. The cbrt
models share the initial estimate and seven explicit Newton updates in
long double. Each keeps its own representation and final conversion.
The exponent models share field extraction and preserve the separate
x87 frexpl path. The nextafter and nexttoward template gives the target
its own type, so comparisons against long double keep their precision.

## Verification

Compared with 4b0b214ee using LLVM 23, math.c shrank by 163 lines.
The folding test now preprocesses math.c with the model prelude before
discovering functions. Its 79 public model names, return types and
parameter lists match the previous source inventory exactly.

For each of -m32 and -m64, compared llvm-dis output for the raw math
bitcode, optimized math bitcode and linked model library. First checked
that the old logf_result and libm_float_result definitions matched after
renaming. Then removed the duplicate definition and redirected its call
in the baseline text. All six comparisons matched line for line except
the disassembler's input path on the ModuleID line. This also checks the
constrained conversions, branch order, unrolled operations and ABI.

Follow-up issues: none
