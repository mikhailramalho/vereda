// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
#include <stdlib.h>

extern unsigned long __VERIFIER_nondet_ulong(void);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
struct box { int *volatile pointer; };

int main(void) {
  uintptr_t address = __VERIFIER_nondet_ulong();
  int *integer = (int *)address;
  int *p = malloc(2 * sizeof *p);
  struct box *box = malloc(sizeof *box);
  if (!p || !box) abort();
  p[0] = 17;
  p[1] = 29;
  int outer = __VERIFIER_nondet_int(), inner = __VERIFIER_nondet_int();
  box->pointer = outer ? (inner ? integer : p + 1) : 0;
  __VERIFIER_assume(address == (uintptr_t)p);
  if (outer && inner)
    __VERIFIER_assert(*box->pointer == 17);
  free(box);
  free(p);
}
