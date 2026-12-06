// A returned recursive invocation's holder is not a name in its caller.
// The unnamed heap box avoids a named store resetting the display context.
// RUN: --unwind 2 --force-malloc-success
// RUN: -m32 --unwind 2 --force-malloc-success
// EXPECT-NOT: ^  copy = holder;$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
struct Box { int *p; };
struct Box *box;
int *second;
__attribute__((noinline)) static void recurse(int *arg, int depth) {
  int *holder = arg;
  if (depth)
    recurse(second, 0);
  int *copy = box->p;
  box->p = holder;
  if (depth)
    __VERIFIER_assert(copy != second);
}
int main(void) {
  box = malloc(sizeof *box);
  box->p = malloc(sizeof *box->p);
  second = malloc(sizeof *second);
  int *first = malloc(sizeof *first);
  recurse(first, 1);
}
