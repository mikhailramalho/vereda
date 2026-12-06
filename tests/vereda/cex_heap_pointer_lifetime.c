// Free/reallocation may invalidate every old holder. Omit rather than guess.
// RUN: --unwind 2 --force-malloc-success
// RUN: -m32 --unwind 2 --force-malloc-success
// RUN: --unwind 2 --force-malloc-success -DREALLOC
// RUN: -m32 --unwind 2 --force-malloc-success -DREALLOC
// EXPECT-NOT: ^  (q|copy) =
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
__attribute__((noinline)) static void release(int *arg) { free(arg); }
int main(void) {
  int *p = malloc(sizeof *p);
  int *q = p;
#ifdef REALLOC
  p = realloc(p, 2 * sizeof *p);
#else
  release(p);
  p = malloc(sizeof *p);
#endif
  int *copy = p;
  __VERIFIER_assert(copy != p);
}
