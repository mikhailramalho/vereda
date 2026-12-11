// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// memcpy of a fixed length to such a choice: one of a[1] and b[0] holds the value
// copied, bytes after the first included (#1365).
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0}, b[3] = {0, 0, 0}, d = 0x01010101;
  int *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0);
  p = p == a ? a + 1 : b;
  memcpy(p, &d, sizeof d);
  __VERIFIER_assert(a[1] != 0x01010101 && b[0] != 0x01010101);
}
