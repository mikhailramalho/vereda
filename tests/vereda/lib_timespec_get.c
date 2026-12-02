// timespec_get with TIME_UTC succeeds with the nanoseconds below a second;
// another base may fail, which leaves ts alone (C17 7.27.2.5).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <time.h>
extern void __VERIFIER_assert(int);

int main(void) {
  struct timespec ts;
  __VERIFIER_assert(timespec_get(&ts, TIME_UTC) == TIME_UTC);
  __VERIFIER_assert(ts.tv_nsec >= 0 && ts.tv_nsec <= 999999999);

  struct timespec m = {7, 7};
  int r = timespec_get(&m, 2);
  __VERIFIER_assert(r == 0 || r == 2);
  if (r == 0)
    __VERIFIER_assert(m.tv_sec == 7 && m.tv_nsec == 7);
  else
    __VERIFIER_assert(m.tv_nsec >= 0 && m.tv_nsec <= 999999999);
  return 0;
}
