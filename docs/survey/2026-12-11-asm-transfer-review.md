# Assembly transfer review

Issue #1444, follow-up to PR #1421 and the assembly transfer survey of
2026-12-10.

The review exposed six ways a transfer could disappear from the program
model. Macro invocations put the name in the mnemonic position. A normal C
call can name a declaration whose implementation is in module assembly or
an uncalled function's assembly. Numeric labels in a different section are
still branch targets, even when the section is omitted from the normalized
instructions. An unrelated preceding call cannot justify an outside-code
exemption. Executable bytes can belong to a defined data global rather than
a function. Finally, an external declaration does not imply outside code
when the program can write its contents.

The refusal scan now reads mnemonic names as well as operands, checks C
calls against assembly definitions, and distinguishes labels in skipped
sections from labels at the assembly site. Transfers to defined globals
include data globals; ordinary data references retain their previous
handling. Both numeric and named transfers into skipped sections count.
The outside-call exemption is metadata attached by the lowering to the
particular assembly call it models, rather than inferred from adjacency.
The macro-name helper distinguishes these overrides from ordinary metadata
directives, so existing per-CPU lowering remains available.
Lowering also preserves macro invocations that shadow modeled mnemonics
such as nop, which otherwise disappear before the scan.
The generated unknown call carries the same provenance so that subsequent
paravirt calls sharing a global retain their exemptions.

A declared global qualifies for that exemption only when its uses prove
that the program does not write it or expose it to a potential writer.
The use walk follows pointer casts, integer casts and field offsets.
Assembly definitions of the storage and textual references from inline code
also invalidate the proof, since these writes have no LLVM use. Loads
and the immediate-address target of the paravirt call are allowed; stores,
atomic updates and escapes are not. This deliberately declines the outside
assumption when there is no such proof, including writes through fields.
No assembly execution or target guessing is introduced.

Thirteen refusal regressions cover the six findings and related spellings: macro
definitions at module and function scope, assembly function definitions at
both scopes, a macro shadowing nop, numeric and named labels in another section, consecutive
outside and program calls, a text-section byte array, and writes to a
scalar or field of an external global, assembly-defined external storage,
and a textual assembly write to that storage. Each expects UNKNOWN with the
assembly-transfer diagnostic and excludes SUCCESSFUL. Each compiles and
aborts natively with address and undefined-behavior sanitizers. For the
external-global cases the native build links the adjacent ops.c; verification
intentionally leaves the declaration external, since that is the condition
under test. All thirteen give SUCCESSFUL with both the original PR code and main.

A positive regression combines rdtsc, an exception table with unused fixup
code and an alternative replacement section; it exits normally natively
and must stay SUCCESSFUL. The native runs use ASan and UBSan without leak
detection.

The existing termination callback test keeps its expectation: termination
reports the IR refusal marker as inline assembly, rather than the ordinary
walker's unsupported diagnostic.

Validation: the complete Ninja build succeeds. All 149 focused assembly and
termination-assembly tests pass. Both prescribed halves of the vereda-labeled
suite finish with zero failures: 2,137 tests per half, with two and three
skipped respectively. The existing paravirt, external get-user call, per-CPU
and termination callback verdicts are preserved.

Kernel `alternative()` exposed a false refusal at `prefetchw`: `.skip`
NOP padding counted as unread executable bytes. The scan now accepts x86
padding with explicit `0x90` fill and counts containing only integers,
operators and this asm's numeric local references. Metadata remains data;
replacement and auxiliary instructions are scanned, with nested section
restoration. Calls, jumps, returns and undecoded executable bytes remain
refused. Leading labels allow whitespace before the colon; comment colons
cannot hide directives or change section tracking. The LDV Linux trees
contain 218 replacement-bearing files and 43 expanded templates:
older section/previous/discard forms, padded prefetch, input/output and
two-replacement alternatives, paravirt calls and raw STAC/CLAC/POPCNT bytes.
Safe instruction forms pass; calls and raw bytes remain conservative
refusals. Auxiliary blocks have synthetic coverage only. `static_cpu_has`
with asm goto still needs the separately unsupported `callbr` mechanism.

Follow-up issues: none.
