// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// No pointer produced this integer: retain general address conversion.
#include <assert.h>
#include <stdint.h>
int main(void) {
  volatile uintptr_t a = 0x1234;
  int *p = (int *)a;
  assert((uintptr_t)p == 0x1234);
  return 0;
}
