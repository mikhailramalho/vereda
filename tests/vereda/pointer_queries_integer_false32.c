// RUN: -m32 --multi-property
// EXPECT: ^Properties: 3 checked, 0 passed, 3 failed
// A pointer made from an integer that is a live object's address reaches that
// object, so it is not true that nothing is allocated there.
#include <assert.h>
#include <stddef.h>
int __VERIFIER_is_allocated(const void *, size_t);
unsigned long __VERIFIER_nondet_ulong(void);
void __VERIFIER_assume(int);
int main(void) {
  char a[4];
  a[0] = 1;
  volatile unsigned long u = (unsigned long)a;
  char *p = (char *)__VERIFIER_nondet_ulong();
  __VERIFIER_assume((unsigned long)p == u);
  assert(!__VERIFIER_is_allocated(p, 1));
  unsigned long m = __VERIFIER_nondet_ulong();
  volatile unsigned long s = (unsigned long)a ^ m;
  char *q = (char *)(s ^ m);
  assert(!__VERIFIER_is_allocated(q, 1));
  unsigned long bits = u;
  char *r;
  __builtin_memcpy(&r, &bits, sizeof r);
  assert(!__VERIFIER_is_allocated(r, 1));
}
