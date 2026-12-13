// RUN: -m32 --property termination --max-k-step 3 -DT=uint8_t
// RUN: -m32 --property termination --max-k-step 3 -DT=uint16_t
// RUN: -m32 --property termination --max-k-step 3 -DT=uint32_t
// RUN: -m32 --property termination --max-k-step 3 -DT=uint64_t
// RUN: -m64 --property termination --max-k-step 3 -DT=uint8_t
// RUN: -m64 --property termination --max-k-step 3 -DT=uint16_t
// RUN: -m64 --property termination --max-k-step 3 -DT=uint32_t
// RUN: -m64 --property termination --max-k-step 3 -DT=uint64_t
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_TERMINATION$
// The reset can preserve x and restore the initial state.
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  T x = 100, y = 2;
  while (x != 0) {
    if (y) {
      --y;
    } else {
      y = 2;
      x -= __VERIFIER_nondet_int() ? 0 : 1;
    }
  }
  return 0;
}
