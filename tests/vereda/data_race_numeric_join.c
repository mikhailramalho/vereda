// The result pointer is observed, so the ordinary walker must model the join.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^TRUE$
#include <threads.h>
int __VERIFIER_nondet_int(void);
static int worker(void *p) { return __VERIFIER_nondet_int(); }
int main(void) {
  thrd_t t;
  int result = 0;
  if (thrd_create(&t, worker, 0) == thrd_success)
    thrd_join(t, &result);
  return result;
}
