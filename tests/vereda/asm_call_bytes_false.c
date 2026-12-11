// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Bytes where an asm stands are code: these are call *%rax (#1444).
#include <stdlib.h>
void reach_error(void) { abort(); }
void fail(void) { reach_error(); }

int main(void) {
  void (*p)(void) = fail;
  __asm__ __volatile__(".byte 0xff, 0xd0" : : "a"(p));
  return 0;
}
