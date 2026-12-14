// RUN: -m32 --unwind 4
// RUN: -m64 --unwind 4
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A pointer argument can denote a heap object. Only odd indices
// are written, so the other cells must keep their calloc value.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
__attribute__((noinline)) void set(unsigned *p, unsigned i) {
  if (i & 1) p[i] = i;
}
int main(void) {
  unsigned *p = calloc(12, sizeof *p);
  if (!p) return 0;
  for (unsigned i = 0; i < 12; ++i)
    set(p, i);
  __VERIFIER_assert(p[10] == 0 && p[11] == 11);
  free(p);
}
