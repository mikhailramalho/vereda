// RUN: --unwind 5
// RUN: --unwind 5 -DEXIT_KIND=1
// RUN: --unwind 5 -DEXIT_KIND=2
// RUN: --unwind 5 --property-file %S/properties/valid-memsafety.prp
// RUN: --unwind 5 --property-file %S/properties/valid-memsafety.prp -DEXIT_KIND=1
// EXPECT: ^VERIFICATION SUCCESSFUL$

#include <stdlib.h>

extern void __VERIFIER_assert(int);
static int *p[4];

int main(void) {
  for (int i = 0; i < 4; ++i) {
    p[i] = malloc(sizeof(int));
    if (!p[i]) {
#if EXIT_KIND == 1
      _Exit(0);
#elif EXIT_KIND == 2
      abort();
#else
      exit(0);
#endif
    }
    *p[i] = i;
#ifdef BAD_CHECK
    __VERIFIER_assert(*p[i] != i);
#else
    __VERIFIER_assert(*p[i] == i);
#endif
  }
  for (int i = 0; i < 4; ++i)
    free(p[i]);
  return 0;
}
