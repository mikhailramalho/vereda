// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 6
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 6
// EXPECT: ^VERIFICATION FAILED$
// A byte array of symbolic size holds a copy of a pointer while make
// returns. The leak check at that return must not refuse it, and nothing frees the block.
extern unsigned __VERIFIER_nondet_uint(void);
#include <stdlib.h>
#include <string.h>
static char *make(unsigned n) {
  return malloc(n);
}
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n < 8 || n > 12)
    return 0;
  unsigned char tmp[n];
  char *p = make(4);
  memcpy(tmp, &p, sizeof p);
  char *q = make(n);
  free(q);
  return 0;
}
