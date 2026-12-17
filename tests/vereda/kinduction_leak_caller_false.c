// RUN: -m32 --k-induction --max-k-step 6 --memory-leak-check --no-reachable-memory-leak
// RUN: -m64 --k-induction --max-k-step 6 --memory-leak-check --no-reachable-memory-leak
// EXPECT: \[lose\.memory-leak\.1\].*forgotten memory
// EXPECT: ^VERIFICATION FAILED$
// The callee's own stack slot dies before the return check.
#include <stdlib.h>
static __attribute__((noinline)) void lose(void) {
  unsigned *volatile saved = malloc(sizeof *saved);
  unsigned i = 0;
  do {
    ++i;
  } while (i * i != 25);
  if (saved) *saved = i;
}
int main(void) {
  lose();
}
