// RUN: --k-induction --max-k-step 16 -DFORM=0
// RUN: --k-induction --max-k-step 16 -DFORM=1
// RUN: --k-induction --max-k-step 16 -DFORM=2
// RUN: --k-induction --max-k-step 16 -DFORM=3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <assert.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), i = 0, s = 0;
#if FORM == 0
  // A disequality guard does not constrain the amount added.
  for (; i != n; ++i)
    s += i & 3;
  assert(s <= n);
#elif FORM == 1
  // The countdown starts above the claimed limit.
  for (i = n + 1; i > 0; --i)
    s += i & 1;
  assert(s <= n);
#elif FORM == 2
  // At n == 0 the first iteration violates the strict header bound.
  do {
    s += (i + 1) & 1;
    ++i;
  } while (i < n);
  assert(s <= n);
#else
  // Widening the proposed bound must leave the C product wrapping at n == 4.
  if (n > 4)
    return 0;
  for (; i < n; ++i)
    s += (i & 1) << 30;
  assert(s <= (1u << 30) * n);
#endif
  return 0;
}
