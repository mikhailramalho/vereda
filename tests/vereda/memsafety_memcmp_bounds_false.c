// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// valid-memsafety: memcmp past an object answers FALSE_DEREF.
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  char a[4] = "abc", b[4] = "abd";
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 5)
    return 0;
  return memcmp(a, b, n) < 0;
}
