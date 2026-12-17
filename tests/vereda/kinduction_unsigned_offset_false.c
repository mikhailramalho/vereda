// RUN: --k-induction --max-k-step 16 -DFORM=0
// RUN: --k-induction --max-k-step 16 -DFORM=1
// RUN: --k-induction --max-k-step 16 -DFORM=2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <assert.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned s = 0;
#if FORM == 0
  // Entry already violates the proposed upper bound when n == 0.
  s = 1;
  for (unsigned i = 1; i < n; ++i)
    s += i & 1;
#elif FORM == 1
  for (unsigned i = 1; i < n; ++i)
    s += i & 3;
#else
  // A guard on one update does not constrain the other arm.
  for (unsigned i = 0; i < 8; ++i)
    if (s < n)
      s += i & 1;
    else
      ++s;
#endif
  assert(s <= n);
  return 0;
}
