// The model's success path must check the output pointer.
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
#include <time.h>
int main(void) {
  struct timespec *volatile ts = 0;
  return clock_gettime(CLOCK_REALTIME, ts);
}
