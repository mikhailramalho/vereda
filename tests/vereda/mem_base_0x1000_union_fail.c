// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// A union-punned 0x1000 address can still equal a second global (#2216).
#include <assert.h>
#include <stdint.h>

int a, b;
int *pa = &a;

int main(void) {
  int *pb = &b;
  if (pa == pb)
    return 0;
  union {
    uintptr_t u;
    int *p;
  } x;
  x.u = 0x1000;
  assert(x.p != pb);
  return 0;
}
