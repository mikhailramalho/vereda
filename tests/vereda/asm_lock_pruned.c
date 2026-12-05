// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
void unused(void) { __asm__ volatile("lock; nop"); }
__attribute__((noinline)) int retained(int value) {
  return value + 1;
}
int main(void) {
  int value = __VERIFIER_nondet_int();
  if ((unsigned)value - (unsigned)value) unused();
  if (value == 4) assert(retained(value) == 5);
}
