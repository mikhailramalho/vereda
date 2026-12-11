// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc
// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
#include <limits.h>
#include <time.h>
int main(void) {
  struct timespec ts;
  if (clock_gettime(CLOCK_REALTIME, &ts) == 0) {
    volatile long stamp = LONG_MIN;
    volatile long elapsed = ts.tv_sec - stamp;
    (void)elapsed;
  }
  return 0;
}
