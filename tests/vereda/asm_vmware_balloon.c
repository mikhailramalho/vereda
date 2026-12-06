// GET_TARGET and GUEST_ID communicate scalars, preserving guest objects.
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "asm_vmware_balloon.h"
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
volatile unsigned long global;
int main(void) {
  unsigned long saved = __VERIFIER_nondet_ulong();
  volatile unsigned long local = saved;
  global = saved;
  struct balloon_result target = balloon(1, __VERIFIER_nondet_ulong());
  struct balloon_result guest = balloon(4, 1);
  __VERIFIER_assert(local == saved && global == saved);
  // Every returned register is initialized, with no promised value.
  volatile unsigned long sink[8] = {target.status, target.cx, target.dx, target.bx,
                                   guest.status, guest.cx, guest.dx, guest.bx};
  return 0;
}
