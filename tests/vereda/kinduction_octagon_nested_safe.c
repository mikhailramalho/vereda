// RUN: -m32 --k-induction --max-k-step 5 -DU=uint8_t
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint8_t
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint16_t
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint16_t
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint32_t
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint32_t
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint64_t
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint64_t
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Octagon analysis time:
// EXPECT: urem 4 in \[
#include <stdint.h>
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  U x = 2;
  while (__VERIFIER_nondet_uint()) {
    for (unsigned j = 0; j < 2; ++j) {
      if (__VERIFIER_nondet_uint() & 1)
        x += 8;
      else
        x += 4;
    }
  }
  __VERIFIER_assert(x % 4 == 2);
  return 0;
}
