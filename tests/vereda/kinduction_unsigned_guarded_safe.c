// RUN: --k-induction --max-k-step 1
// RUN: --k-induction --max-k-step 1 -DWIDE
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A merged update can add a bit or leave the sum unchanged.
#include <assert.h>
#ifdef WIDE
typedef unsigned long long count_t;
extern count_t __VERIFIER_nondet_ulonglong(void);
#else
typedef unsigned count_t;
extern count_t __VERIFIER_nondet_uint(void);
#endif
int main(void) {
#ifdef WIDE
  count_t n = __VERIFIER_nondet_ulonglong();
#else
  count_t n = __VERIFIER_nondet_uint();
#endif
  count_t s = 0;
  for (count_t i = 0; i < n; ++i)
    if (s < n)
      s += i & 1;
  assert(s <= n);
  return 0;
}
