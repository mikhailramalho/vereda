// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A vector nothing wrote gives the same value at each read, and a written one
// the value written.
#include <assert.h>
typedef int v4 __attribute__((vector_size(16)));
int __VERIFIER_nondet_int(void);
int main(void) {
  v4 a, b, c, d, *p = &b;
  int n = __VERIFIER_nondet_int();
  if (n)
    c = (v4){1, 2, 3, 4};
  d = a;
  assert(d[0] == a[0]);
  assert((*p)[1] == b[1]);
  assert(c[2] == c[2] && (!n || c[2] == 3));
}
