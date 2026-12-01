// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// valid-memsafety: memset past its object answers FALSE_DEREF.
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  char a[4];
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 8)
    return 0;
  memset(a, 0, n);
  return a[0];
}
