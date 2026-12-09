// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
#include <stdint.h>
int g[4];
int main(void) {
  uintptr_t a = (uintptr_t)(g + 4);
  int *p = (int *)a;
  *p = 1;
  return 0;
}
