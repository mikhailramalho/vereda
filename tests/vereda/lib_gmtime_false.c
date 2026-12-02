// From 67768036191676800 on, the year is past tm_year INT_MAX and gmtime_r
// returns null, so asserting a result for every j must fail (for j >= 1).
// EXPECT: ^VERIFICATION FAILED$
#include <time.h>
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int j = __VERIFIER_nondet_int();
  __VERIFIER_assume(j >= -2 && j <= 1);
  time_t x = 67768036191676799 + j;
  struct tm b;
  __VERIFIER_assert(gmtime_r(&x, &b) == &b);
  return 0;
}
