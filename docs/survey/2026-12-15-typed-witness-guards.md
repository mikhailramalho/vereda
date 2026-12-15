# Keep typed witness arithmetic validity through folding

Issue #1815, following draft #1786 and #1159.

A witness is a proposal, not an assumption. Its initiation and preservation
obligations must cover both the truth of its C expression and the conditions
under which that expression can be evaluated at its C types. Modular equality
alone does not provide those conditions.

The reproducer is `(x + 1) - 1 == x`, with `x` a signed `long`. At LONG_MAX,
the old frontend and importer encode true: encoding the arithmetic as
bitvectors loses the overflow condition even though the intermediate addition
is undefined in C. The new path encodes false at that value. The reproduction
was checked at both 32 and 64 bits, using the original frontend snapshot and
the changed frontend with the same encoding probe. This is a difference in the
claim being checked, independent of whether an unrelated program property can
already be proved by another invariant.

The marked copy now requests Clang's recovering signed arithmetic, shift and
integer divisor instrumentation before LLVM folding. This uses the actual C
operand types and promotions, including the target-dependent width of `long`.
Unsigned arithmetic continues to wrap; promotion of an unsigned char to int
does not introduce an artificial eight-bit overflow condition. The verified
program itself is compiled as before.

In the private module, a validity cell starts true at each marker evaluation.
For a sanitizer diamond, its exact branch condition is accumulated into that
cell before the diagnostic branch is removed. A statically failing diagnostic
sets validity false on its own path. The marker receives validity AND its
original Boolean expression. Only then are undefined-behaviour assumptions
stripped and mem2reg/simplifycfg run. The reset prevents checks in an earlier
iteration or the loop body from constraining the next proposal. Untaken source
branches add no validity requirement. There is no arithmetic range guess,
solver assumption, instruction-count switch, or time-dependent decision.

The existing closed integer DAG importer additionally accepts the arithmetic
with-overflow intrinsics and their field extraction. The walker encodes those
intrinsics through its existing exact overflow operations. General calls and
side effects remain rejected. Division remains explicitly rejected by the
frontend. Remainder, already accepted, now keeps its zero-divisor and signed
minimum/remainder-minus-one guards. Expressions whose source control flow
cannot be folded to the existing header DAG remain unsupported and are dropped;
this change does not add a general control-flow expression importer.

Verification combines two different observations. A C++ encoding probe consumes
bitcode produced by the production Python witness compiler and checks concrete
boundary truth values. It covers signed add, subtract, multiply and negation,
remainder, shifts, unsigned wrapping, integer promotion, and constant untaken
operands at both target widths. Its loop-shaped source also checks that validity
does not become a loop-carried input. Separately, safe and FAILED C twins use a
cancelling long expression relating two loop variables. Both require the witness
to be imported and check unreach-call at both widths.

The 44-configuration comparison covers all 20 existing kinduction_witness C
fixtures and both new twins, at 32 and 64 bits. The original frontend plus main's
binary and the new frontend plus the changed binary agree: 28 SUCCESSFUL,
10 FAILED, and six UNKNOWN, with no changed verdict or lost answer. No benchmark
or timing comparison was performed.

Native ASan+UBSan execution agrees with both twins at 64 bits. The installed
LLVM 23 compiler lacks 32-bit sanitizer runtime libraries. Clang 21 builds both
32-bit sanitizer executables, but the execution sandbox stops native 32-bit
startup with SIGSYS. Supplementary qemu-i386 execution gives normal completion
for the safe twin and the intended error trap for the FAILED twin, without
sanitizer diagnostics. This is not a substitute for native 32-bit execution.
The requested ctest halves and their outcomes are recorded in REPORT.md.

Follow-up issues: #1159, general control-flow witness expressions and the remaining witness-import work; native 32-bit sanitizer execution in an environment that permits its system calls.
