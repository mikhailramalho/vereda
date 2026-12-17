// RUN: --k-induction --max-k-step 16 -DFORM=0
// RUN: --k-induction --max-k-step 16 -DFORM=1
// RUN: --k-induction --max-k-step 16 -DFORM=2
// RUN: --k-induction --max-k-step 16 -DFORM=3
// RUN: --k-induction --max-k-step 16 -DFORM=4
// RUN: --k-induction --max-k-step 16 -DFORM=0 -DSIGNED
// RUN: --k-induction --max-k-step 16 -DFORM=1 -DSIGNED
// RUN: --k-induction --max-k-step 16 -DFORM=2 -DSIGNED
// RUN: --k-induction --max-k-step 16 -DFORM=3 -DSIGNED
// RUN: --k-induction --max-k-step 16 -DFORM=4 -DSIGNED
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#ifdef SIGNED
typedef int count_t;
extern int __VERIFIER_nondet_int(void);
#else
typedef unsigned count_t;
extern unsigned __VERIFIER_nondet_uint(void);
#endif

int main(void) {
#ifdef SIGNED
  count_t n = __VERIFIER_nondet_int();
  if (n < 0)
    return 0;
#else
  count_t n = __VERIFIER_nondet_uint();
#endif
  count_t i = 0, s = 0;
#if FORM == 0
  for (; i != n; ++i)
    s += i & 1;
  assert(s <= n);
#elif FORM == 1
  for (i = n; i > 0; --i)
    s += i & 1;
  assert(s <= n);
#elif FORM == 2
  if (!n)
    return 0;
  do {
    s += i & 1;
    ++i;
  } while (i < n);
  assert(s <= n);
#elif FORM == 3
  for (; i < n; ++i) {
    s = 0;
    for (count_t j = i; j < n; ++j)
      s += j & 1;
    assert(s <= n);
  }
#else
  if (n > 1000000)
    return 0;
  for (; i < n; ++i)
    s += i & 3;
  assert(s <= 3 * n);
#endif
  return 0;
}
