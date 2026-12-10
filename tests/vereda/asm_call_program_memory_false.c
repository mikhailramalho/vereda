// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The function an inline asm calls stores through a null pointer (#1400).
int *p;
void bad(void) { *p = 1; }

int main(void) {
  __asm__ __volatile__("sub $128, %%rsp\ncall bad\nadd $128, %%rsp" : : :
                       "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "cc");
  return 0;
}
