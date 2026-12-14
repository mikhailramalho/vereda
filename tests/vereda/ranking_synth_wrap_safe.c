// RUN: -m32 --property termination --max-k-step 3 -DT=uint8_t
// RUN: -m32 --property termination --max-k-step 3 -DT=uint16_t
// RUN: -m32 --property termination --max-k-step 3 -DT=uint32_t
// RUN: -m32 --property termination --max-k-step 3 -DT=uint64_t
// RUN: -m64 --property termination --max-k-step 3 -DT=uint8_t
// RUN: -m64 --property termination --max-k-step 3 -DT=uint16_t
// RUN: -m64 --property termination --max-k-step 3 -DT=uint32_t
// RUN: -m64 --property termination --max-k-step 3 -DT=uint64_t
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// The two end states are excluded before incrementing.
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  T max = (T)-1, x = max - 101;
  while (x < max - 1)
    x += __VERIFIER_nondet_int() ? 2 : 1;
  return 0;
}
