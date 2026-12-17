// RUN: -m32 --unwind 14
// RUN: -m64 --unwind 14
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
// The first element is written at a symbolic offset, so the frame proof
// gives up before asking the solver whether the path settles the
// allocation's null alternative, and the loop is unrolled.
// q[3] is 3 only for o = 0.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
__attribute__((noinline)) void set(unsigned *p, unsigned i) { p[i] = i; }
int main(void) {
  unsigned *q = calloc(16, sizeof *q);
  if (!q) return 0;
  unsigned o = __VERIFIER_nondet_uint() % 4;
  unsigned *p = q + o;
  for (unsigned i = 0; i < 12; ++i)
    set(p, i);
  __VERIFIER_assert(q[3] == 3);
  free(q);
}
