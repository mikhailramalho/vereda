// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// An inline asm that calls through an operand may call any function of the
// program, here one that reaches the error; no name in its text says so
// (#1400).
#include <stdlib.h>
void reach_error(void) { abort(); }
void fail(void) { reach_error(); }

int main(void) {
  __asm__ __volatile__("sub $128, %%rsp\ncall *%0\nadd $128, %%rsp" : : "r"(fail) :
                       "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "cc");
  return 0;
}
