// RUN: -m32 --k-induction --max-k-step 7 --no-summarize-array-loops --memory-leak-check --no-reachable-memory-leak
// RUN: -m64 --k-induction --max-k-step 7 --no-summarize-array-loops --memory-leak-check --no-reachable-memory-leak
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Once the global is cleared, the expired frame cannot retain p.
#include <stdlib.h>
unsigned *root;
static __attribute__((noinline)) void remember(unsigned *p) {
  unsigned *volatile tmp = p;
  (void)tmp;
}
int main(void) {
  unsigned *p = malloc(sizeof *p);
  if (!p) return 0;
  root = p;
  unsigned i = 0;
  do {
    *p = i;
    ++i;
  } while (i * i != 16);
  remember(p);
  root = 0;
}
