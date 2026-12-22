// RUN: -m32 --force-malloc-success
// RUN: -m64 --force-malloc-success
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED .*object-out-of-bounds
// A conditional owner excluded on a sibling path must remain reachable
// after the join, including through a one-past address.
#include <stdint.h>
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
static int fallback;

int main(void) {
  int *p = &fallback;
  uintptr_t raw = __VERIFIER_nondet_ulong();
  unsigned active = __VERIFIER_nondet_uint();
  if (active)
    p = malloc(sizeof(*p));
  else if ((int *)raw == p)
    __VERIFIER_assert(*p == 0);
  if (active && raw == (uintptr_t)(p + 1))
    __VERIFIER_assert(*(int *)raw == 0);
}
