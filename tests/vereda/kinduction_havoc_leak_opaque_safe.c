// RUN: -m32 --k-induction --max-k-step 6 --memory-leak-check --no-reachable-memory-leak --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --memory-leak-check --no-reachable-memory-leak --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Inductive step walk time
// EXPECT-NOT: Inductive step unavailable
// The allocation is freed even if tick skips the store to slot.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void tick(unsigned **);
static unsigned *slot;
int main(void) {
  unsigned *p = calloc(4, sizeof *p);
  if (!p) return 0;
  unsigned i = 0;
  slot = p;
  do {
    if (i == 1) tick(&slot);
    p[i & 3] = i;
    ++i;
  } while (__VERIFIER_nondet_uint());
  free(p);
  slot = 0;
}
