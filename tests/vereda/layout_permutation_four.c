// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdint.h>
void reach_error(void) { __builtin_abort(); }
int a, b, c, d;
int main(void) {
  uintptr_t A = (uintptr_t)&a, B = (uintptr_t)&b;
  uintptr_t C = (uintptr_t)&c, D = (uintptr_t)&d;
  if (D < B && B < C && C < A)
    reach_error();
  return 0;
}
