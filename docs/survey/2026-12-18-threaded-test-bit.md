# Threaded x86 test_bit

The bt/btl/btq memory-input, register-output `bt %2,%1; sbb %0,%0`
idiom now shares the kernel bit-operation lowering. The signed bit index
selects the operand word by arithmetic shift (five or six bits), then selects
the bit within that word. The result is the sign extension of the bit: zero
or all ones. Register offsets beyond the first word and negative offsets use
the same calculation as bts/btr/btc. Immediate offsets are admitted only in
the first 32 bits, matching the existing Ir restriction. Register-only asm
remains excluded by the early threaded scan.

The load is one word-sized volatile plain load, explored as one SC event.
It is deliberately not an LLVM atomic load. As in the existing unlocked
bts tests, a plain access conflicting with a locked atomic write is reported
as a data race: C11 requires both conflicting accesses to be atomic to avoid
that race. ASan/UBSan cannot detect this race, particularly inside inline asm.

The ten ILP32 cafe_ccic task/property pairs of #2186 were run with
incremental BMC and k-induction. Without this change all ten return UNKNOWN,
and the reason reported is not variable_test_bit but a later free-related
refusal: ldv_free's excluded free call for the unreach-call, no-overflow and
no-data-race pairs, and threaded free signature or address reuse (#2188) for
the four valid-memsafety pairs.

With this change no bt asm remains in the prepared IR. The unreach-call and
no-overflow pairs and the cil-2 no-data-race pair stop at a numeric pthread
handle initializer; the four valid-memsafety pairs and the cil-1 no-data-race
pair exceed 90 seconds exploring SC executions. No pair changes verdict, and
none stops at another x86 bit or flag form.

Six new thread_test_bit regressions return UNKNOWN on main. With this lowering the two safe cases return TRUE, the two failing
reachability cases return FALSE_REACH, and the two no-data-race cases return
FALSE_DATARACE. Both ILP32 and LP64 are covered, including btl/btq, immediate
and register constraints, a bit beyond the first word, and a set bit at a
negative register offset. Native LP64 ASan/UBSan runs pass the safe cases
and abort in reach_error for the failing cases. Race cases exit normally:
ASan/UBSan do not check data races. Native ILP32 sanitizer builds were not run, for lack of an i386 ASan runtime.

The thread, asm, bit and race tests (1,097) and the full vereda suite pass.

Follow-up issues: none
