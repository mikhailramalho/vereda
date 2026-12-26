// Ignoring a worker result must preserve all accesses in the worker.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^FALSE_DATARACE$
#include <threads.h>
int __VERIFIER_nondet_int(void);
static int x;
static int worker(void *p) {
  x++;
  return __VERIFIER_nondet_int();
}
int main(void) {
  thrd_t t;
  if (thrd_create(&t, worker, 0) == thrd_success) {
    x++;
    thrd_join(t, 0);
  }
}
