// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
#include <stdlib.h>
int main(void) {
  char *a = calloc(1000, 1);
  if (!a) return 0;
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  int scan[4] = {1, 2, 0, 3};
  char *p = a;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = 0;
    while (scan[j & 3]) ++j;
    if (p == a + 17) for (;;) {}
    if (p) {
      if (*p) break;
      ++p;
    }
  }
  free(a);
  return 0;
}
