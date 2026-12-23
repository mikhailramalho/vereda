// RUN: -m32 --k-induction --property unreach-call --witness -
// RUN: -m64 --k-induction --property unreach-call --witness -
// EXPECT: Summarised 3 array loop
// EXPECT: ABSTRACT SUMMARY
// EXPECT: unreplayed scalar loop summary
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// EXPECT-NOT: type: "target"
// The failing execution needs more than one iteration. If witness
// minimization cannot reproduce it, keep the exact verdict and diagnostic.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static void check(int ok) {
  if (!ok) {
    reach_error();
    abort();
  }
}
int n;
int main(void) {
  n = __VERIFIER_nondet_int();
  if (n < 2) return 1;
  if (n > 0x1fffffff) abort();
  int *a = malloc(n * sizeof(*a));
  if (!a) abort();
  for (int i = 0; i < n; ++i)
    a[i] = __VERIFIER_nondet_int();
  for (int i = 0; i < n; ++i)
    if (a[i] > n) a[i] = a[i]; else a[i] = n;
  for (int i = 0; i < n; ++i)
    check(a[i] <= n);
  return 1;
}
