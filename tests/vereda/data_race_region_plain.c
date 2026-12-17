// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// A plain access outside the region still conflicts.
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
  x = 2;
  pthread_join(h, 0);
  return 0;
}
