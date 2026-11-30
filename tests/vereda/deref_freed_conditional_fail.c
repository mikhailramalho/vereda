// A free on one branch kills the object on that path only: the write on
// the path that did not free passes, and the read after the paths join
// fails only where c is not 0.
// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.\d+\]  line 23  dereference failure: invalidated dynamic object$
// EXPECT-NOT: FAILED .*line 2[0-2]  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);

int main(void) {
  int *p = malloc(sizeof(int));
  if (!p)
    return 0;
  *p = 0;
  int c = __VERIFIER_nondet_int();
  if (c)
    free(p);
  if (!c)
    *p = 1;
  return *p;
}
