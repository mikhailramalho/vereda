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
// A callee can restore the global after a tentative update.
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
static T a[2];
__attribute__((noinline)) static void step(void) {
  a[1] -= 2;
  if (__VERIFIER_nondet_int())
    a[1] += 2;
}
int main(void) {
  a[1] = 101;
  while (a[1] > 1)
    step();
  return 0;
}
