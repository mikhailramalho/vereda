// RUN: -m32 --k-induction --max-k-step 7 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 7 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Inductive step unavailable
// A failed realloc preserves its input. Only the replacement
// remains a valid target on a successful call.
#include <stdlib.h>
int main(void) {
  unsigned *p = malloc(sizeof *p);
  if (!p) return 0;
  for (unsigned i = 0; i < 5; ++i) {
    unsigned *alias = p;
    unsigned *q = realloc(p, (i + 2) * sizeof *q);
    if (!q) {
      *(volatile unsigned *)alias = 7;
      break;
    }
    p = q;
    if (i == 3) *(volatile unsigned *)p = i;
  }
  free(p);
}
