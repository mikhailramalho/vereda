// RUN: -m32 --k-induction --max-k-step 5 -DU=uint8_t -DMAXIMUM=UINT8_MAX
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint8_t -DMAXIMUM=UINT8_MAX
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint16_t -DMAXIMUM=UINT16_MAX
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint16_t -DMAXIMUM=UINT16_MAX
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint32_t -DMAXIMUM=UINT32_MAX
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint32_t -DMAXIMUM=UINT32_MAX
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint64_t -DMAXIMUM=UINT64_MAX
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint64_t -DMAXIMUM=UINT64_MAX
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  U x = MAXIMUM - 2;
  while (__VERIFIER_nondet_uint()) {
    x += (__VERIFIER_nondet_uint() & 1) ? 6 : 10;
  }
  __VERIFIER_assert(x % 2 == 1);
  return 0;
}
