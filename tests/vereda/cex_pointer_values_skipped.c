// A pointer into an object no name in scope reaches gets no line (#525): a
// heap object, and a local of a function that has returned.
// RUN: --unwind 2 --force-malloc-success
// EXPECT: ^  last = &g;$
// EXPECT-NOT: ^  (h|p|sink\[[01]\]) =
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int g;
int *sink[2], *last;
static int *f(void) {
  int y = 1;
  return &y;
}
int main(void) {
  int *h = malloc(sizeof(int));
  sink[0] = h;
  int *p = f();
  sink[1] = p;
  int *q = __VERIFIER_nondet_int() ? &g : 0;
  last = q;
  __VERIFIER_assert(q == 0);
  return 0;
}
