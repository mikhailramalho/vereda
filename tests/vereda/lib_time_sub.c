// Linux time is nonnegative or -1 on failure; subtracting LONG_MAX fits.
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <limits.h>
#include <time.h>
int main(void) {
  volatile long stamp = LONG_MAX;
  volatile long elapsed = time(0) - stamp;
  (void)elapsed;
  return 0;
}
