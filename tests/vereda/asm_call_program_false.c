// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// An inline asm that calls a function of the program runs it, and here it
// reaches the error. The walker runs nothing for an asm, so it refuses one
// that names a function of the program (#1400).
#include <stdlib.h>
void reach_error(void) { abort(); }
void fail(void) { reach_error(); }

int main(void) {
  __asm__ __volatile__("sub $128, %%rsp\ncall fail\nadd $128, %%rsp" : : :
                       "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "cc");
  return 0;
}
