// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Locals of two active calls never share an address.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void reach_error(void) { abort(); }

__attribute__((noinline)) void f(uintptr_t outer) {
  int x = 0;
  int *volatile p = &x;
  if ((uintptr_t)p == outer) reach_error();
  if (!outer) f((uintptr_t)p);
}

int main(void) {
  f(0);
  return 0;
}
