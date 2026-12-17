// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^TRUE$
// The verifier lock spans function boundaries.
#include <pthread.h>

extern void __VERIFIER_atomic_begin(void);
extern void __VERIFIER_atomic_end(void);
int x;

void enter(void) { __VERIFIER_atomic_begin(); }
void leave(void) { __VERIFIER_atomic_end(); }

void *t(void *a) {
  enter();
  x = 1;
  leave();
  return 0;
}

int main(void) {
  pthread_t h;
  pthread_create(&h, 0, t, 0);
  __atomic_store_n(&x, 2, __ATOMIC_SEQ_CST);
  pthread_join(h, 0);
  return 0;
}
