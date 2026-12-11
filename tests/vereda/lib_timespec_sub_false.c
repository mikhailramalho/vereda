// The CLOCK_REALTIME lower bound must preserve genuine subtraction overflow.
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
#include <limits.h>
#include <time.h>
int main(void) {
  struct timespec ts;
  if (timespec_get(&ts, TIME_UTC) == TIME_UTC) {
    volatile long stamp = LONG_MIN;
    volatile long elapsed = ts.tv_sec - stamp;
    (void)elapsed;
  }
  return 0;
}
