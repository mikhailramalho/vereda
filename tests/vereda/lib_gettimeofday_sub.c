// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc
// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc
// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <sys/time.h>
void reach_error(void) { abort(); }
int main(void) {
  struct timeval tv;
  struct timezone tz = {1234, 5678}, old = tz;
  int r = gettimeofday(&tv, &tz);
  if (r == 0) {
    volatile long stamp = LONG_MAX;
    volatile long elapsed = tv.tv_sec - stamp;
    (void)elapsed;
    if (tv.tv_sec < 0 || tv.tv_usec < 0 || tv.tv_usec >= 1000000)
      reach_error();
  } else if (r != -1 || (errno != EFAULT &&
             !(sizeof(long) == 4 && errno == EOVERFLOW))) {
    reach_error();
  }
  for (unsigned i = 0; i < sizeof(tz); ++i) {
    unsigned char byte = ((unsigned char *)&tz)[i];
    if (byte != 0 && byte != ((unsigned char *)&old)[i])
      reach_error();
  }
  return 0;
}
