// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc
// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
#include <limits.h>
#include <sys/time.h>
int main(void) {
  struct timeval tv;
  if (gettimeofday(&tv, 0) == 0) {
    volatile long stamp = LONG_MIN;
    volatile long elapsed = tv.tv_sec - stamp;
    (void)elapsed;
  }
  return 0;
}
