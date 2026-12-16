// RUN: --k-induction --max-k-step 1 -DFORM=0
// RUN: --k-induction --max-k-step 1 -DFORM=1
// RUN: --k-induction --max-k-step 1 -DFORM=2
// RUN: --k-induction --max-k-step 1 -DFORM=3
// RUN: --k-induction --max-k-step 1 -DFORM=4
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned s = 0;
#if FORM == 0
  if (n < 1)
    return 0;
  s = 1;
  for (unsigned i = 1; i < n; ++i)
    s += i & 1;
  assert(s <= n);
#elif FORM == 1
  // At n == 0 the loop is skipped and i <= n fails on entry.
  for (unsigned i = 1; i < n; ++i)
    s += i & 1;
  assert(s <= n);
#elif FORM == 2
  // Preserve the initial gap even for a conditional increment.
  if (n < 1)
    return 0;
  for (unsigned i = 1; n > i; ++i)
    if (i & 1)
      ++s;
  assert(s < n);
#elif FORM == 3
  for (unsigned i = 0; i < n; ++i) {
    s = 0;
    for (unsigned j = 1; j < i; ++j)
      s += j & 1;
    assert(s <= i);
  }
#else
  if (n < 1)
    return 0;
  for (unsigned i = 1; i < n; ++i)
    s += i & 1;
  unsigned j = s;
  while (j < n)
    ++j;
  assert(j == n);
#endif
  return 0;
}
