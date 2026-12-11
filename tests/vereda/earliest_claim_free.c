// The invalid free is the first violation on every run: at the first call
// when x is 1, else at the second; an invalid free ends the run, so the
// later read of array[x] is always in bounds. Choosing the earliest claim on
// the model's path keeps the per-site free claim (#1391).
// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: --property-file %S/properties/valid-memsafety.prp --unwind 2
// RUN: --property-file %S/properties/valid-memsafety.prp --incremental-solver
// EXPECT: ^FALSE_FREE$
// EXPECT: ^  FAILED       \[dispose\.free-non-dynamic-memory\.1\]  line 18  dereference failure: free\(\) of non-dynamic memory$
// EXPECT-NOT: array bounds violated
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int object;
int array[1];
volatile int sink;
static int get(int *p) { return *p; }
static void dispose(void *p) { free(p); }
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x < 2);
  sink = get(&array[0]);
  dispose(x ? &object : 0);
  sink = get(&array[x]);
  dispose(&object);
  return 0;
}
