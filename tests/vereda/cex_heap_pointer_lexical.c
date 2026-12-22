// RUN: --unwind 2 --force-malloc-success
// RUN: -m32 --unwind 2 --force-malloc-success
// EXPECT: ^  before = alpha;$
// EXPECT: ^  after = before;$
// EXPECT-NOT: ^  after = alpha;$
// EXPECT: ^VERIFICATION FAILED$
// Take the first eligible name in lexical order and forget it on rebinding.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int *sink;
int main(void) {
  int *zeta = malloc(sizeof *zeta);
  int *alpha = zeta;
  int *before = zeta;
  alpha = malloc(sizeof *alpha);
  sink = alpha;
  int *after = zeta;
  __VERIFIER_assert(before != after);
}
