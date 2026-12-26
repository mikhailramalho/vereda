// A numeric return also stored in shared memory escapes.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^UNKNOWN$
#include <pthread.h>
#include <stdint.h>
int __VERIFIER_nondet_int(void);
static void *escaped;
static void *worker(void *p) {
  return escaped = (void *)(intptr_t)__VERIFIER_nondet_int();
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
