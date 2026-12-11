// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The asm calls a function of the program by the symbol name its
// declaration gives it, which is not its name in the IR (#1444).
#include <stdlib.h>
void reach_error(void) { abort(); }
void fail(void) __asm__("\001zzz");
void fail(void) { reach_error(); }

int main(void) {
  __asm__ __volatile__("sub $128, %%rsp\ncall zzz\nadd $128, %%rsp" : : :
                       "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "cc");
  return 0;
}
