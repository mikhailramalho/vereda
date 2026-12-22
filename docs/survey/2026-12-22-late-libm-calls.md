# Library calls introduced by LLVM passes

The early libmToIntrinsics step precedes InstCombine. Model linking follows
that combine, but does not convert its new intrinsic-capable declarations.
Overflow settling also combines after linking. Main reproduces the missing
sqrt, exp2 and exp2l bodies at both pointer widths. A missing body gives a
fresh result, so even the negative test can fail for the wrong reason.

The combining passes now receive TargetLibraryInfo whose availability is
limited to functions with C library models, supported libm intrinsic
lowering (including all three widths), and byte-transfer primitives. Formatted-output handlers remain available,
including the empty-printf constant fold. The policy iterates LLVM's complete
library-function enumeration,
rather than maintaining a list of rewrite targets. This matters because exp2
and exp2l have no model to link: simply linking a second time cannot resolve
them. Unsupported target calls must not be synthesized in the first place.
Calls the source already makes retain their existing handling.

The module also repeats libm lowering before the first model link and after
late overflow settling. The late resolution links only when a used declaration
names a model. LinkOnlyNeeded loads the needed dependency closure and
linkModels instruments only newly added bodies. No combining pass runs after
this final resolution. Newly lowered program operations respect dynamic
rounding, while linked models retain nearest-rounding semantics.

This preserves ordinary instruction and intrinsic folding, plus library
simplification for modeled calls. Disabling all library availability was
rejected: it prevents a string comparison fold and makes the existing sprintf
pointer-sign test exhaust its unwind bound. Re-linking alone was also tested
and rejected because it leaves exp2, exp2l and putchar unresolved. The final
policy combines supported library optimization with resolution after passes.

The relevant library simplification families include pow to exp2 (including
long double), pow to sqrt, unsafe-math pow to cbrt, scaling with ldexp,
fabs and copysign, and narrowing double calls to float calls such as sqrtf.
The cbrt candidate stayed as pow in both strict C and fast-call IR probes
with unsafe floating-point function attributes under LLVM 23. Its strict C
regression checks the pow model's documented bound; cbrt itself already has
a model and remains an available target. Library availability also gates printf substitutions with
puts/putchar and library-dependent strlen simplifications. Calls introduced
by these transformations reach intrinsic lowering or demand-driven model
linking after the last combining pass. Stream output also has existing
walker handlers. Intrinsic instruction folds remain available. Stream printf's return permits output errors, so the regression
uses ignored output results and checks a separate exact string length.

| Candidate | Resolution in this pipeline |
|---|---|
| pow half power to sqrt | Supported intrinsic, converted again after combining |
| pow base two to exp2, including long double | Unsupported target unavailable; retain modeled pow |
| pow cube-root candidate | Not observed in the tested LLVM 23 configurations; cbrt models remain available |
| ldexp and its intrinsic | C model, linked on demand |
| fabs and copysign | Supported intrinsics |
| Width narrowing such as sqrtf | Same intrinsic table, with all C suffixes |
| printf to puts | Model available and linked on demand |
| printf to putchar | Target unavailable; retain handled printf |
| Empty printf and strlen folds | Preserved |

Two regression files cover twelve call patterns at both pointer widths:
late_libcall.c checks the right value of every pattern, and
late_libcall_false.c gives one wrong expected value per pattern, selected
by -DCASE, so each pattern has its own FAILED run at each width. Both reject
missing-body diagnostics. The original two reproducers are kept as the
half-power and long-double base-two cases. Natively, the safe file runs
clean under ASan, UBSan and LeakSanitizer at 64 bits and unsanitized at 32
bits, and every wrong-value case traps at both widths.

Before the fix, the half-power, base-two and long-double base-two patterns
gave FAILED for the safe file (a missing sqrt, exp2 or exp2l body returns a
fresh value); the other patterns already gave the right verdict. After it,
every run gives its expected verdict with no missing-body warning.

The full vereda suite passed (9,266 passed, 127 expected skips), and the
guard mutation run caught all 22 mutations.

Median wall time of three runs on the two LLVM IR fixtures, main against
this change, run side by side:

| Fixture | Main (s) | Changed (s) |
|---|---:|---:|
| 32_floppy.c.ll | 44.1 | 44.7 |
| 27_exStbFb.c.ll | 2.30 | 2.36 |

Every timing run returned FAILED; the differences are within noise.

Follow-up issues: none
