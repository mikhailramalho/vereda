// RUN: -m32 --k-induction --max-k-step 5 -DU=uint8_t
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint8_t
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint16_t
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint16_t
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint32_t
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint32_t
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint64_t
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint64_t
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  U x = 2;
  while (x < 95) {
    x += (__VERIFIER_nondet_uint() & 1) ? 7 : 14;
    __VERIFIER_assert(x <= 107);
  }
  return 0;
}
