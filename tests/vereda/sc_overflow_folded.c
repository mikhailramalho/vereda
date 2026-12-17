// RUN: --property-file %S/properties/no-overflow.prp --unwind 1
// EXPECT-NOT: No overflow check
// EXPECT: Walking main
// Clang instruments the addition. Preparation can fold it after mem2reg.
#include <pthread.h>

int shared;

void *worker(void *arg) {
  int x = 1;
  shared = x + 1;
  return arg;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return shared - 2;
}
