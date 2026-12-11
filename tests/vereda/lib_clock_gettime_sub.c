// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc
// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc
// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <time.h>
void reach_error(void) { abort(); }
int main(void) {
  const clockid_t clocks[] = {
    CLOCK_REALTIME, CLOCK_REALTIME_COARSE, CLOCK_TAI, CLOCK_MONOTONIC,
    CLOCK_MONOTONIC_RAW, CLOCK_MONOTONIC_COARSE, CLOCK_BOOTTIME,
    CLOCK_PROCESS_CPUTIME_ID, CLOCK_THREAD_CPUTIME_ID
  };
  for (unsigned i = 0; i < sizeof(clocks) / sizeof(clocks[0]); ++i) {
    struct timespec ts;
    int r = clock_gettime(clocks[i], &ts);
    if (r == 0) {
      // TAI's offset-update bounds are deliberately not assumed by the model.
      if (clocks[i] != CLOCK_TAI) {
        volatile long stamp = LONG_MAX;
        volatile long elapsed = ts.tv_sec - stamp;
        (void)elapsed;
        if (ts.tv_sec < 0)
          reach_error();
      }
      if (ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000)
        reach_error();
    } else if (r != -1 || (errno != EINVAL && errno != EFAULT &&
               !(sizeof(long) == 4 && errno == EOVERFLOW))) {
      reach_error();
    }
  }
  return 0;
}
