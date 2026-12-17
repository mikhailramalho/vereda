// RUN: --property-file %S/properties/unreach-call.prp --unwind 18
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each copy writes a fresh allocation. Reading the same source at a new
// offset should not expand all the previous copies through shared memory.
#include <stdlib.h>
#include <string.h>

extern void __VERIFIER_assume(int);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n > 0 && n <= 4096);
  unsigned char *src = malloc(8192);
  if (!src)
    return 0;
  memset(src, 7, 8192);
  for (unsigned i = 0; i < 16; ++i) {
    unsigned char *p = malloc(n);
    if (!p)
      break;
    unsigned k = __VERIFIER_nondet_uint();
    __VERIFIER_assume(k < 4096);
    memcpy(p, src + k, n);
    if (p[0] != 7)
      reach_error();
    free(p);
  }
  free(src);
}
