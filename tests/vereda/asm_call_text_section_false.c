// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Code an asm puts in .text runs where the asm stands (#1444).
#include <stdlib.h>
void reach_error(void) { abort(); }
void fail(void) { reach_error(); }

int main(void) {
  void (*p)(void) = fail;
  __asm__ __volatile__(".pushsection .text\n\tcall *%0\n\t.popsection" : : "r"(p));
  return 0;
}
