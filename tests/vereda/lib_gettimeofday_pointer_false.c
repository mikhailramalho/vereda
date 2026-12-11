// The model's success path must check the output pointer.
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
#include <sys/time.h>
int main(void) {
  struct timeval *volatile tv = 0;
  return gettimeofday(tv, 0);
}
