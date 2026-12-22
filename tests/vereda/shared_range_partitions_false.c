// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: ^VERIFICATION FAILED$
// Separate fills of the same candidates write different bytes. A shorter
// second fill can leave the byte written by the first.
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

int main(void) {
  unsigned char *a = calloc(4096, 1), *b = calloc(4096, 1), *c = calloc(4096, 1);
  if (!a || !b || !c)
    return 0;
  unsigned d = __VERIFIER_nondet_uint(), r = __VERIFIER_nondet_uint();
  unsigned n = __VERIFIER_nondet_uint(), m = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 4096 && m <= 4096);
  unsigned char *dst = d == 0 ? a : d == 1 ? b : c;
  unsigned char *p = r == 0 ? a : r == 1 ? b : c;
  memset(dst, 4, n);
  memset(dst, 5, m);
  __VERIFIER_assert(p[8] != 4);
}
