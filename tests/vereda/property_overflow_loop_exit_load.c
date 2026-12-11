// RUN: -m32 --property-file %S/properties/no-overflow.prp --unwind 5
// RUN: -m64 --property-file %S/properties/no-overflow.prp --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// EXPECT-NOT: FALSE_OVERFLOW
// The negative exit returns -1 for nonnegative inputs. Preserve its pointer
// through an exit phi instead of loading through a later iteration's pointer.
#include <stdlib.h>
#ifdef NATIVE
int __VERIFIER_nondet_int(void) { return 2; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
static void *allocate(void) {
  void *p = malloc(sizeof(int));
  if (!p)
    abort();
  return p;
}
static int rec(int *op) {
  if (*op < 0) {
    int r = *op;
    free(op);
    return r;
  }
  int *next = allocate();
  *next = *op - 1;
  free(op);
  return rec(next);
}
volatile int sink;
int main(void) {
  int *qq = allocate();
  *qq = 2147483647;
  int *pp = allocate();
  *pp = __VERIFIER_nondet_int();
  if (*pp < 0)
    return 0;
  if (*pp > 3)
    return 0;
  *qq += (rec(pp) == -1 ? -1 : 1);
  sink = *qq;
  free(qq);
  return 0;
}
