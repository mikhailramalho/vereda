// Clearing alignment bits preserves the entry of an explicitly aligned function.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern void __VERIFIER_assert(int);
__attribute__((aligned(32), noinline)) static int target(void) { return 7; }
int main(void) {
  uintptr_t address = (uintptr_t)&target;
  int (*f)(void) = (int (*)(void))(address & ~(uintptr_t)31);
  __VERIFIER_assert(f() == 7);
}
