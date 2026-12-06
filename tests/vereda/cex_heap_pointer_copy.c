// A whole local can name a heap pointer copied later in the same invocation.
// RUN: --unwind 2 --force-malloc-success
// RUN: -m32 --unwind 2 --force-malloc-success
// EXPECT: ^  q = p;$
// EXPECT: ^  r = q;$
// EXPECT-NOT: ^  r = p;$
// EXPECT-NOT: ^  p = p;$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int *sink;
int main(void) {
  int *p = malloc(sizeof *p);
  int *q = p;
  p = malloc(sizeof *p);
  sink = p;
  int *r = q;
  __VERIFIER_assert(r != q);
}
