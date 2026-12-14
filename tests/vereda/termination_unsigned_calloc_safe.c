// RUN: -m32 --property-file %S/properties/termination.prp --unwind 1
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^TRUE$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned n = (__VERIFIER_nondet_uint() & 1023) + 1;
  unsigned bytes = 2 * n;
  char *a = calloc(n, 2);
  if (!a) return 0;
  for (unsigned j = 0; j < bytes; ++j) a[j] = 1;
  a[bytes - 1] = 0;
  unsigned i = 0;
  while (a[i]) ++i;
  free(a);
  return 0;
}
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
