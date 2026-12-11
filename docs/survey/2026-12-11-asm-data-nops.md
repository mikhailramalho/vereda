# Literal x86 NOP data in inline asm

The transfer scan introduced by #1421 rejected all data directives in code. Issue #1454 needs a narrow exception for the bytes emitted by Linux put_user, not a general instruction decoder. It builds on the unmerged asm stack (#1374, #1399, #1421, #1432).

The new decoder parses comma-separated literal integers for .byte, .word and .long, with the target x86 little-endian byte order. It consumes the whole directive as a concatenation of 90 (optionally prefixed by 66) or 0f 1f /0 NOPs. ModRM determines whether SIB and displacement bytes follow. Displacement contents are arbitrary: NOP does not access that apparent memory operand. Prefixes and operands must fit the architectural 15-byte instruction limit. Symbols, arithmetic, incomplete operands or instructions, other opcode extensions, and every other opcode remain refused. A directive must contain complete instructions; adjacent directives are not joined. Other module architectures keep their refusal. The change only relaxes the transfer scan; it does not remove memory clobbers or invent outputs.

The kernel can patch 66 66 90 to stac at boot. STAC only sets the AC flag used for supervisor user-access checks; Vereda does not model those privilege/access-control checks or that flag, so it adds no program-state effect in this model. The decoder nevertheless accepts the bytes as written, not a possible patched replacement. In particular, a .byte sequence spelling STAC itself is not accepted. This does not implement a general model of kernel alternatives.

Eleven regressions cover the put_user prefix NOP, five-byte NOP, all recommended 1–9 byte forms, SIB and displacement forms, register form, concatenation and .word/.long byte order, and refusal of UD2, truncation, expressions, symbols, non-x86 triples, nonzero /reg and overlong instructions. The four C tests run natively under ASan and UBSan (leak detection disabled because ptrace is unavailable); all exit zero. All eleven focused ctests pass. Before the change all eleven give the asm-transfer refusal.

The LDV search found 18 matching tasks. Both binaries ran all 18 with unreach-call, incremental BMC and k-induction, 30 seconds each, at concurrency 18 on CPUs 60–79. Before: one correct SUCCESSFUL, one asm-transfer UNKNOWN (sg), sixteen timeouts. After: the same correct SUCCESSFUL and seventeen timeouts. sg proceeds past its asm with no refusal before the deadline. No wrong answer was observed. Timeouts do not prove the tasks safe.

The vereda suite passes.

Follow-up issues: none required for this scoped decoder; general kernel patching and full instruction decoding remain outside its scope.
