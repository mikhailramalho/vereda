// RUN: -m32 --force-malloc-success
// RUN: -m64 --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Decode a raw address on the branch without the allocation, then
// decode it again after both branches join.
#include <stdint.h>
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
static int fallback = 123;

int main(void) {
  int *p = &fallback;
  uintptr_t raw = __VERIFIER_nondet_ulong();
  unsigned active = __VERIFIER_nondet_uint();
  if (active) {
    p = malloc(sizeof(*p));
    *p = 456;
  } else if ((int *)raw == &fallback) {
    __VERIFIER_assert(*(int *)raw == 123);
  }
  if (raw == (uintptr_t)p)
    __VERIFIER_assert(*(int *)raw == (active ? 456 : 123));
}
