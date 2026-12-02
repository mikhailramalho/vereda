// RUN: --multi-property
// EXPECT: FAILED +\[main\.null-pointer-dereference\.1\]  line 13  dereference failure: NULL pointer$
// EXPECT: ^VERIFICATION FAILED$
// posix_memalign stores through memptr, so a null memptr is a null
// dereference; glibc's prototype marks memptr nonnull, which the model must
// not inherit, or the null check on its store is dropped (#698).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  void *slot = 0;
  void **m = __VERIFIER_nondet_int() ? &slot : 0;
  int r;
  r = posix_memalign(m, 16, 32);
  if (!r && m)
    free(*m);
  return 0;
}
