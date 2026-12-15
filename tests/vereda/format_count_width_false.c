// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// RUN: -m32 --k-induction --max-k-step 5 -DLOCALE_DIGITS
// RUN: -m64 --k-induction --max-k-step 5 -DLOCALE_DIGITS
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdio.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
static int first, count;
int main(void) {
  for (unsigned i = 0; i < 200; ++i) {
    __VERIFIER_assert(count < 1);
#ifdef LOCALE_DIGITS
    printf("%I*u%n", 1, i, &count);
#else
    printf("%*u%n", 1, i, &count);
#endif
  }
  return first;
}
