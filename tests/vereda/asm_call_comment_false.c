// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// A comment may stand between a label and the call glued to it (#1444).
#include <stdlib.h>
void reach_error(void) { abort(); }
void fail(void) { reach_error(); }

int main(void) {
  void (*p)(void) = fail;
  __asm__ __volatile__("1:/**/call *%0" : : "r"(p));
  return 0;
}
