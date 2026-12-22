// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// Both a variable offset on one object and a choice of objects can hit
// roots[0]. The last write may erase the only remaining heap pointer.
#include <pthread.h>
#include <stdlib.h>

extern unsigned __VERIFIER_nondet_uint(void);
void *roots[2], *other;

void *worker(void *arg) {
  roots[0] = malloc(8);
  return 0;
}

int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
  roots[__VERIFIER_nondet_uint() & 1] = roots[0];
  void **slot = __VERIFIER_nondet_uint() ? &other : &roots[0];
  *slot = 0;
}
