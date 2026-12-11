// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The symbol an inline asm calls is a label of another asm, in a function
// no call reaches; from there the run goes on to the error (#1400).
#include <stdlib.h>
void reach_error(void) { abort(); }

void never_called(void) {
  __asm__ __volatile__("entry_point:");
  reach_error();
}

int main(void) {
  __asm__ __volatile__("sub $128, %%rsp\ncall entry_point\nadd $128, %%rsp" : : :
                       "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "cc");
  return 0;
}
