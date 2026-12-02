// difftime is time1 - time0 in seconds, rounded once from the exact
// difference as glibc's on x86 (C17 7.27.2.2). The times go through
// volatile locals so that clang cannot fold the calls.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <limits.h>
#include <time.h>
extern void __VERIFIER_assert(int);

int main(void) {
  volatile time_t a = 1700000000, b = -5, big = 9007199254740993, one = 1;
  volatile time_t max = LLONG_MAX, min = LLONG_MIN;

  __VERIFIER_assert(difftime(a, b) == 1700000005);
  __VERIFIER_assert(difftime(b, a) == -1700000005);
  __VERIFIER_assert(difftime(a, a) == 0);
  // 2^53 + 1 - 1 is 2^53 exactly; converting each time to double first
  // would give 2^53 - 1.
  __VERIFIER_assert(difftime(big, one) == 9007199254740992.0);
  // 2^64 - 1 rounds to 2^64.
  __VERIFIER_assert(difftime(max, min) == 0x1p64);
  __VERIFIER_assert(difftime(min, max) == -0x1p64);
  return 0;
}
