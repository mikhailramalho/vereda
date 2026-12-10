// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// A return and an exit come before the first allocation, where nothing can
// be lost. The same callee then returns twice more: once while main still
// holds the object, and once after main dropped its only pointer (#1243).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int helper(int x) { return x + 1; }
int main(void) {
  int n = helper(__VERIFIER_nondet_int());
  if (n == 3)
    exit(0);
  int *p = malloc(sizeof *p);
  if (!p)
    return 0;
  *p = n;
  n += helper(*p);
  p = 0;
  n += helper(n);
  return n == 7;
}
