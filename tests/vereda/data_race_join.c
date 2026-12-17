// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
// The first write precedes create. The final read follows join.
// An unrelated failed assertion must not count as a race.
#include <pthread.h>

extern void __VERIFIER_assert(int);
int shared;
static void *worker(void *arg) {
  ++shared;
  return 0;
}

int main(void) {
  pthread_t t;
  shared = 1;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  __VERIFIER_assert(shared == 1);
  return 0;
}
