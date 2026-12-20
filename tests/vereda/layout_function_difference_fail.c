// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// A difference from a function's address can be added back: the compare
// of the sum with b still observes a, so b may start where a ends.
#include <stdint.h>
void reach_error(void) { __builtin_abort(); }
void f(void) {}
char a[4], b[4];
int main(void) {
  uintptr_t d = (uintptr_t)(a + 4) - (uintptr_t)f;
  if (d + (uintptr_t)f == (uintptr_t)b)
    reach_error();
  return 0;
}
