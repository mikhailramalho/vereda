// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A copy into a block of unknown size moves the pointer to another word.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
char *g;
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 1000)
    return 0;
  void *s[20] = {0};
  g = malloc(n + 500);
  if (!g)
    return 0;
  s[2] = malloc(8);
  memcpy(g + 16, s, sizeof s);
  s[2] = 0;
  return 0;
}
