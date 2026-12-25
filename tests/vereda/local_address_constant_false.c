// RUN: -m64 --unwind 2 --property unreach-call
// RUN: -m32 --unwind 2 --property unreach-call
// RUN: -m64 --k-induction --property unreach-call
// RUN: -m64 --unwind 2 --property unreach-call --overflow-check
// EXPECT: ^VERIFICATION FAILED$
// A local whose address is only compared may lie at any aligned address,
// so the constant can be the one it has (#2622).
#include <stdint.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  char a[16];
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 9)
    return 0;
  n = n + 1;
  if ((uintptr_t)a == (uintptr_t)0x40000000 && n == 5)
    reach_error();
  return 0;
}
