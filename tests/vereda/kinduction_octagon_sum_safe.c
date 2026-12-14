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
  U x = 3, y = 99;
  while (__VERIFIER_nondet_uint()) {
    if (__VERIFIER_nondet_uint() & 1) {
      x += 3;
      y -= 3;
    } else {
      ++x;
      --y;
    }
  }
  __VERIFIER_assert((U)(x + y) == 102);
  return 0;
}
