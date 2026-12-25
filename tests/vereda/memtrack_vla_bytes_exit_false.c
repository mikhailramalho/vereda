// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 6
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 6
// EXPECT: ^VERIFICATION FAILED$
// The byte array of symbolic size held the only pointer to the block, and
// one of its bytes is changed before the program ends.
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
  tmp[1] ^= 64;
  exit(tmp[0] == 1);
}
