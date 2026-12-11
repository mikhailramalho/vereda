// The free in dispose is one claim for both calls, made at the first, which
// is safe (x is 0). The run reads array[2] out of bounds before the second
// free, so the bounds violation is reported, not the claim solved first (#1391).
// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: --property-file %S/properties/valid-memsafety.prp --unwind 2
// RUN: --property-file %S/properties/valid-memsafety.prp --incremental-solver
// EXPECT: ^FALSE_DEREF$
// EXPECT: Violated property:\n  file \S+ line 22 column 10 function main\n  dereference failure: array bounds violated$
// EXPECT: ^  FAILED       \[main\.array-bounds-violated\.1\]  line 22  dereference failure: array bounds violated$
// EXPECT-NOT: free\(\) of non-dynamic memory
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int object;
int array[1];
volatile int sink;
static void dispose(void *p) { free(p); }
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x < 2 && x * x == 0);
  dispose(x ? &object : 0);
  sink = array[2];
  dispose(&object);
  return 0;
}
