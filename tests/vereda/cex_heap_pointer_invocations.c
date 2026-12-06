// Identical pointer values in separate calls still have separate local names.
// RUN: --unwind 2 --force-malloc-success
// RUN: -m32 --unwind 2 --force-malloc-success
// EXPECT: (?s)  copy = holder;.*  copy = holder;
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int *sink;
__attribute__((noinline)) static void copy_pointer(int *arg) {
  int *holder = arg;
  int *copy = holder;
  sink = copy;
}
int main(void) {
  int *p = malloc(sizeof *p);
  copy_pointer(p);
  copy_pointer(p);
  __VERIFIER_assert(sink != p);
}
