// RUN: -m64
// RUN: -m64 -DEXTRA
// RUN: -m64 -DJUMP
// RUN: -m64 -DMISMATCH
// RUN: -m64 -DINDIRECT
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
#if defined(MISMATCH) || defined(INDIRECT)
void update(int n) {}
#else
void update(void) {}
#endif
#ifdef INDIRECT
void (*volatile target)(int) = update;
void other(void) {}
void (*volatile alternative)(void) = other;
#endif
int main(void) {
#ifdef INDIRECT
  asm volatile("call *%0" : : "r"(target) : "rax", "rdi", "rsi", "rcx", "rdx",
               "r8", "r9", "r10", "r11", "memory", "cc");
#else
#ifdef EXTRA
  asm volatile("nop; call update"
#elif defined(JUMP)
  asm volatile("jmp update"
#else
  asm volatile("call update"
#endif
               : : : "rax", "rdi", "rsi", "rcx", "rdx", "r8", "r9", "r11",
#if defined(EXTRA) || defined(JUMP) || defined(MISMATCH)
               "r10",
#endif
               "memory", "cc");
#endif
}
