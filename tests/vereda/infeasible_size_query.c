// RUN: --unwind 3 -DOP=4 --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Unwinding loop

#include <string.h>
#include <stdio.h>
#include <stdlib.h>

extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assert(int);
extern void __VERIFIER_nondet_memory(void *, unsigned long);

char dst[256], src[256];
volatile unsigned ticks;

int main(void) {
  unsigned char x = __VERIFIER_nondet_uchar();
#ifdef EARLIER_FAILURE
  __VERIFIER_assert(0);
#endif
  // A square cannot be 3 modulo 256. The solver must discover that the
  // path is impossible when resolving the symbolic memory length, which
  // it asks only where the write needs a constant one (scanf's %s into a
  // heap object here; infeasible_size_symbolic.c has the others).
#ifdef ZERO_LENGTH
  if (x == 0) {
#else
  if ((unsigned char)(x * x) == 3) {
#endif
#if OP == 1
    memcpy(dst, src, x);
#elif OP == 2
    memmove(dst, src, x);
#elif OP == 3
    __VERIFIER_nondet_memory(dst, x);
#elif OP == 4
    char *p = malloc(x);
    if (p)
      scanf("%s", p);
#else
    memset(dst, 0, x);
#endif
#ifdef ZERO_LENGTH
    __VERIFIER_assert(0);
#else
    for (unsigned i = 0; i < 1000; ++i)
      ++ticks;
#endif
  }
#ifdef SIBLING_FAILURE
  else
    __VERIFIER_assert(0);
#endif
  return 0;
}
