// No false alarm: the claims in get and dispose are reached several times,
// on symbolic pointers, and no arrival violates them (#1391).
// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: --property-file %S/properties/valid-memsafety.prp --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
int object;
int array[1];
volatile int sink;
static int get(int *p) { return *p; }
static void dispose(void *p) { free(p); }
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  sink = get(&array[0]);
  dispose(x ? 0 : malloc(sizeof(int)));
  sink = get(x ? &object : &array[0]);
  dispose(malloc(sizeof(int)));
  return 0;
}
