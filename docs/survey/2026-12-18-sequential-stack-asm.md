# Sequential x86 stack and bit idioms

The sequential walk gave unconstrained results to register push/pop
pairs and flags saves in #2194. Recognize a balanced native-width
register copy and reuse the source value, including its provenance.
For a flags save, reuse the per-thread model from #2193. EFLAGS bit 1
is set and the other bits stay nondeterministic. This describes neither
the full flags register nor correlations with preceding instructions.

The register-indirect bit update in the report omits the memory output.
LLVM can already have folded a subsequent load before inline assembly
lowering. Refuse such updates on executed paths. Declared bit operations
continue through the existing lowering.

Keep the existing ud2 policy tested by asm_bug and asm_bug_false. A trap
followed by unreachable ends the path. Otherwise allow resumption as in
the kernel WARN handler, even though a standalone user process normally
dies on SIGILL.

GCC with ASan and UBSan at -O0 -mno-red-zone on both ILP32 and LP64
returned normally for the copy and bit-1 probes and reached abort for
the failing copy twin and the register-indirect bit update. The copy
input in native replay was 0x12345678.

Follow-up issues: none
