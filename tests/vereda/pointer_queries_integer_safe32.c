// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A pointer made from the address of a live object is allocated as far as the
// object goes, and a small literal address never is.
#include <assert.h>
#include <stddef.h>
#include <stdlib.h>
int __VERIFIER_is_allocated(const void *, size_t);
unsigned long __VERIFIER_nondet_ulong(void);
void __VERIFIER_assume(int);
int main(void) {
  char a[4];
  a[0] = 1;
  volatile unsigned long u = (unsigned long)a;
  char *p = (char *)__VERIFIER_nondet_ulong();
  __VERIFIER_assume((unsigned long)p == u);
  assert(__VERIFIER_is_allocated(p, 4));
  assert(!__VERIFIER_is_allocated(p, 5));
  assert(!__VERIFIER_is_allocated((char *)16, 1));
}
