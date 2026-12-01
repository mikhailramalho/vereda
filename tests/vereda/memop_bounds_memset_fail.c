// memset at an offset into a heap object fails only where offset and
// length together pass its end: offset 3 and length 6 into 8 bytes.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.memset-out-of-bounds\.1\]  line 21  dereference failure: memset length exceeds object bounds$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char *p = malloc(8);
  if (!p)
    return 0;
  unsigned off = __VERIFIER_nondet_uint(), n = __VERIFIER_nondet_uint();
  if (off > 8 || n > 8)
    return 0;
  if (off + n > 8 && !(off == 3 && n == 6))
    return 0;
  memset(p + off, 0, n);
  free(p);
  return 0;
}
