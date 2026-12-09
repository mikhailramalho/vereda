// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
#include <stdint.h>
int main(void) {
  int *q = 0;
  uintptr_t a = (uintptr_t)q;
  int *p = (int *)a;
  *p = 1;
  return 0;
}
