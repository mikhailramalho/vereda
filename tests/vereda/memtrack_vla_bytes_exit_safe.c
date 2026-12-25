// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 6
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 6
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The only copy of the pointer is in a byte array of symbolic size that is
// alive when the program ends, so the block is reachable.
extern unsigned __VERIFIER_nondet_uint(void);
#include <stdlib.h>
#include <string.h>
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n < 8 || n > 12)
    return 0;
  __attribute__((aligned(8))) unsigned char tmp[n];
  char *p = malloc(4);
  memcpy(tmp, &p, sizeof p);
  p = 0;
  exit(tmp[0] == 1);
}
