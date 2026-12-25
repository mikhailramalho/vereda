// RUN: -m64 --unwind 2 --property unreach-call
// RUN: -m32 --unwind 2 --property unreach-call
// RUN: -m64 --k-induction --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A local's address compared as a pointer with one made from any integer
// (#2622). The integer is not aligned as the local is.
#include <stdint.h>
extern void reach_error(void);
extern unsigned long __VERIFIER_nondet_ulong(void);

int main(void) {
  _Alignas(16) char a[16];
  uintptr_t n = __VERIFIER_nondet_ulong();
  char *p = (char *)(n | 1);
  if (a == p)
    reach_error();
  return 0;
}
