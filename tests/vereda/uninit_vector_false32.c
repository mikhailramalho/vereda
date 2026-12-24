// RUN: -m32 --multi-property
// EXPECT: ^Properties: 3 checked, 0 passed, 3 failed
// A vector nothing wrote holds any value, read directly, through a pointer or
// after a write on one path only.
#include <assert.h>
typedef int v4 __attribute__((vector_size(16)));
int __VERIFIER_nondet_int(void);
int main(void) {
  v4 a, b, c, *p = &b;
  if (__VERIFIER_nondet_int())
    c = (v4){1, 2, 3, 4};
  assert(a[0] != 5);
  assert((*p)[1] != 5);
  assert(c[2] != 5);
}
