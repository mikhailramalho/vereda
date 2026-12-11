// TIME_UTC uses Linux CLOCK_REALTIME, whose seconds are nonnegative.
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <limits.h>
#include <time.h>
int main(void) {
  struct timespec ts;
  if (timespec_get(&ts, TIME_UTC) == TIME_UTC) {
    volatile long stamp = LONG_MAX;
    volatile long elapsed = ts.tv_sec - stamp;
    (void)elapsed;
  }
  return 0;
}
