// RUN: -m32 --k-induction --max-k-step 6 --memory-leak-check --no-reachable-memory-leak --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --memory-leak-check --no-reachable-memory-leak --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Inductive step walk time
// EXPECT-NOT: Inductive step unavailable
// EXPECT: forgotten memory
// EXPECT-NOT: Proved by k-induction
// The call may retain p through slot. A possible retained address is
// not a guaranteed root on the paths where the call is skipped.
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
  if (i < 5) free(p);
  slot = 0;
}
