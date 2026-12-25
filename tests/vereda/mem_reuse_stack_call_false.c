// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// A local of the second call can take the address the first call's had.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void reach_error(void) { abort(); }

__attribute__((noinline)) uintptr_t f(void) {
  int x = 0;
  int *volatile p = &x;
  return (uintptr_t)p;
}

int main(void) {
  uintptr_t a = f(), b = f();
  if (a == b) reach_error();
  return 0;
}
