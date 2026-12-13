// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FALSE_DEREF
// EXPECT-NOT: Proved by k-induction
// The fifth store is the first one outside the object.
#include <stdlib.h>
int main(void) {
  unsigned *p = calloc(4, sizeof *p);
  if (!p) return 0;
  unsigned i = 0;
  do {
    p[i] = i;
    ++i;
  } while (i * i != 25);
  free(p);
}
