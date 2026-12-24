// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^(UNKNOWN|FALSE_MEMTRACK)$
// The words of g cannot be listed, so the lost pointer must not give a proof.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
void **g;
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), i = __VERIFIER_nondet_uint();
  if (n > 1000 || i > n)
    return 0;
  g = malloc((n + 20) * sizeof *g);
  if (!g)
    return 0;
  void *p = malloc(8), *s[20];
  for (int k = 0; k < 20; k++)
    s[k] = p;
  memcpy(g + i, s, sizeof s);
  memset(s, 0, sizeof s);
  memcpy(g + i, s, sizeof s);
  return 0;
}
