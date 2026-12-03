// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack (#32): the global holds a pointer made from an address
// equal to the object's, which points to it.
#include <stdint.h>
#include <stdlib.h>
extern uintptr_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
int *g;
int main(void) {
  uintptr_t a = (uintptr_t)malloc(sizeof(int)), b = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(b == a);
  g = (int *)b;
  return 0;
}
