// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -m32
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -DRETURN_END
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -DRETURN_END -m32
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -DREPEAT_CALLS
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -DREPEAT_CALLS -m32
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -DRECURSIVE
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -DRECURSIVE -m32
// EXPECT: ^FALSE_MEMTRACK$
// EXPECT: ^VERIFICATION FAILED$
// A returned frame cannot keep its heap allocation reachable at exit.
#include <stdlib.h>
__attribute__((noinline)) void f(unsigned n) {
  int *volatile p = malloc(4);
  if (n)
    f(n - 1);
}
int main(void) {
#ifdef RECURSIVE
  f(1);
#else
  f(0);
#endif
#ifdef REPEAT_CALLS
  f(0);
#endif
#ifdef RETURN_END
  return 0;
#else
  exit(0);
#endif
}
