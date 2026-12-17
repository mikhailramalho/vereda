// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
// Each access is atomic, even though they use different mechanisms.
#include <pthread.h>

extern void __VERIFIER_atomic_begin(void);
extern void __VERIFIER_atomic_end(void);
int x;

void *t(void *a) {
  __VERIFIER_atomic_begin();
  x = 1;
  __VERIFIER_atomic_end();
  return 0;
}

int main(void) {
  pthread_t h;
  pthread_create(&h, 0, t, 0);
  __atomic_store_n(&x, 2, __ATOMIC_SEQ_CST);
  pthread_join(h, 0);
  return 0;
}
