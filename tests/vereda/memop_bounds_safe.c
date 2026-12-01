// Memory operations that stay within their objects pass: up to the end of
// a local, a global and a heap object, a length 0 at an object's end, and
// memmove within one array.
// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED
#include <stdlib.h>
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);

char g[16];

int main(void) {
  char a[16] = "abcdefghijklmno";
  unsigned n = __VERIFIER_nondet_uint(), off = __VERIFIER_nondet_uint();
  if (n > 16 || off > 16 || off + n > 16)
    return 0;
  memcpy(g + off, a, n);
  memset(a + off, 'x', n);
  memmove(a, a + off, 16 - off);
  memcpy(a + 16, g, 0);
  char *p = malloc(n);
  if (!p)
    return 0;
  memcpy(p, a + off, n);
  memset(p, 0, n);
  free(p);
  return g[0] + a[0];
}
