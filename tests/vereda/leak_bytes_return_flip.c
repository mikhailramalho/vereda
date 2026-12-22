// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// expect FAILED (valid-memtrack): the byte flipped leaves no pointer to the block at main's return
#include <stdlib.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
unsigned char g[sizeof(void *)];
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  memcpy(g, &p, sizeof p);
  p = 0;
  if (__VERIFIER_nondet_int())
    g[0] ^= 0xff;
  return 0;
}
