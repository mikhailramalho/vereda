// RUN: -m32 --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT: Checking bound k = 7
// EXPECT-NOT: Checking bound k = 3
// EXPECT-NOT: Solving inductive step
// Two calls share one loop cut. The longer call must retain its upper
// bound when the shorter call is visited.
#include <stdarg.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

unsigned sum(unsigned limit, ...) {
  va_list ap;
  va_start(ap, limit);
  unsigned s = 0;
  for (unsigned i = 0; i < limit; ++i)
    s += va_arg(ap, unsigned);
  va_end(ap);
  return s;
}

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned m = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 6);
  __VERIFIER_assume(m <= 2);
  unsigned x = sum(n, 1u, 2u, 3u, 4u, 5u, 6u);
  unsigned y = sum(m, 1u, 2u);
  __VERIFIER_assert(x <= 20 && y <= 3);
}
