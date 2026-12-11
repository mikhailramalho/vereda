// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The name an inline asm calls ends in a constant operand, and with it
// names a function of the program that reaches the error (#1370).
#include <stdlib.h>
void reach_error(void) { abort(); }
void fail_4(void) { reach_error(); }

int main(void) {
  __asm__ __volatile__("sub $128, %%rsp\ncall fail_%P0\nadd $128, %%rsp" : : "i"(4) :
                       "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "cc");
  return 0;
}
