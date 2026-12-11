// A real current timestamp minus LONG_MIN overflows, even at the epoch.
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
#include <limits.h>
#include <time.h>
int main(void) {
  volatile long stamp = LONG_MIN;
  volatile long elapsed = time(0) - stamp;
  (void)elapsed;
  return 0;
}
