// timespec_get's nanoseconds go up to 999999999, so asserting they stay
// below it must fail (for 999999999 only).
// EXPECT: ^VERIFICATION FAILED$
#include <time.h>
extern void __VERIFIER_assert(int);

int main(void) {
  struct timespec ts;
  timespec_get(&ts, TIME_UTC);
  __VERIFIER_assert(ts.tv_nsec < 999999999);
  return 0;
}
