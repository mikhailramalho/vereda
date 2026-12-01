// Memory operations on pointers that are never null, nor freed, pass: on
// locals, globals, a checked malloc, and a struct copied through pointers
// (an llvm.memcpy clang makes). Every one is reached.
// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED
#include <stdlib.h>
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);

struct big {
  long x[8];
};
struct big g, h;
char buf[16];

static void copy(struct big *d, const struct big *s) { *d = *s; }

int main(void) {
  char a[16], b[16] = "abcdefghijklmno";
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 16)
    return 0;
  memcpy(a, b, n);
  memmove(buf, a, n);
  memset(buf, 'x', n);
  char *p = malloc(16);
  if (!p)
    return 0;
  memcpy(p, b, 16);
  int r = memcmp(p, b, 16);
  char *f = memchr(p, 'e', 16);
  copy(&g, &h);
  free(p);
  return r + (f != 0) + (int)g.x[0];
}
