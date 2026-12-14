// RUN: -m32 --dump-ir-too --k-induction --max-k-step 3
// RUN: -m64 --dump-ir-too --k-induction --max-k-step 3
// EXPECT: %x = alloca i32
// EXPECT: load i32, ptr %x
// EXPECT: Loop invariant candidate %x urem 3 in \[1,2\)
// EXPECT: Checking bound k = 3
// EXPECT: FAILED +\[main\.assertion\.
// EXPECT: ^VERIFICATION FAILED$
#include <stdint.h>

extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned x = 1;
  // Taking the address blocks promotion. InstCombine later drops the
  // unused conversion, leaving only direct accesses and lifetime markers.
  uintptr_t address = (uintptr_t)&x;
  (void)address;
  while (x < 93) {
    x += (__VERIFIER_nondet_uint() & 1) ? 9 : 15;
    if (__VERIFIER_nondet_uint())
      __VERIFIER_assert(x % 3 == 1 && x != 28);
  }
  return 0;
}
