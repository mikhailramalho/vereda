// RUN: -m32 --k-induction --max-k-step 7 --no-summarize-array-loops --memory-leak-check --no-reachable-memory-leak
// RUN: -m64 --k-induction --max-k-step 7 --no-summarize-array-loops --memory-leak-check --no-reachable-memory-leak
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Clearing the global removes the last root before main returns.
#include <stdlib.h>
unsigned *root;

int main(void) {
  unsigned *p = malloc(sizeof *p);
  if (!p) return 0;
  root = p;
  unsigned i = 0;
  do {
    *p = i;
    ++i;
  } while (i * i != 16);
  root = 0;
}
