// RUN: -m32 --k-induction --max-k-step 2 --memory-leak-check --no-reachable-memory-leak
// RUN: -m64 --k-induction --max-k-step 2 --memory-leak-check --no-reachable-memory-leak
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The suspended caller's stack slot keeps the allocation reachable.
#include <stdlib.h>
static __attribute__((noinline)) unsigned count(void) {
  unsigned i = 0;
  do {
    ++i;
  } while (i * i != 25);
  return i;
}
int main(void) {
  unsigned *volatile saved = malloc(sizeof *saved);
  unsigned n = count();
  if (saved) *saved = n;
  free(saved);
}
