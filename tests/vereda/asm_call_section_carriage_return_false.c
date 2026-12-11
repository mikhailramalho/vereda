// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// A carriage return ends the statement that ends the other section, and the
// call after it runs (#1444).
#include <stdlib.h>
void reach_error(void) { abort(); }
void fail(void) { reach_error(); }

int main(void) {
  void (*p)(void) = fail;
  __asm__ __volatile__(".pushsection .discard\n\t.popsection\rcall *%0" : : "r"(p));
  return 0;
}
