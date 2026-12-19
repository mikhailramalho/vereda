// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
#include <stdlib.h>
void reach_error(void) { abort(); }
extern unsigned long __VERIFIER_nondet_ulong(void);
int main(void) {
  unsigned long x = __VERIFIER_nondet_ulong(), y;
  __asm__ volatile ("push %1 ; pop %0" : "=r" (y) : "r" (x));
  if (y != x) reach_error();
  return 0;
}
