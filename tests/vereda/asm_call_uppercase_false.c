// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The assembler reads a mnemonic in any case of letters (#1444).
#include <stdlib.h>
void reach_error(void) { abort(); }
void fail(void) { reach_error(); }

int main(void) {
  void (*p)(void) = fail;
  __asm__ __volatile__("CALL *%0" : : "r"(p));
  return 0;
}
