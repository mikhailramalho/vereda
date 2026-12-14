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
// The final stride may cross 1. No step can underflow.
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  T x = 101;
  while (x > 1)
    x -= __VERIFIER_nondet_int() ? 2 : 1;
  return 0;
}
