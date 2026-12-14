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
static U g = 1;
__attribute__((noinline)) static void advance(unsigned a) {
  if (a & 1)
    g += 4;
  else
    g += 12;
}
static unsigned residue(U x) { return x % 4; }
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    advance(__VERIFIER_nondet_uint());
  }
  __VERIFIER_assert(residue(g) == 1);
  return 0;
}
