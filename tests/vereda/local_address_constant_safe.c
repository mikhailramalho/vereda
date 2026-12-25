// RUN: -m64 --unwind 2 --property unreach-call
// RUN: -m32 --unwind 2 --property unreach-call
// RUN: -m64 --k-induction --property unreach-call
// RUN: -m64 --unwind 2 --property unreach-call --overflow-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The constants compared are ones no aligned local that is not null has.
#include <stdint.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  _Alignas(16) char a[16];
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 9)
    return 0;
  n = n + 1;
  if ((uintptr_t)a == (uintptr_t)0x40000001 && n == 5)
    reach_error();
  if ((uintptr_t)a == 0 || ((uintptr_t)a & 15) == 4)
    reach_error();
  return 0;
}
