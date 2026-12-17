// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// EXPECT: data race with main
#include <pthread.h>

extern unsigned __VERIFIER_nondet_uint(void);
unsigned cells[2];

static void *worker(void *arg) {
  cells[__VERIFIER_nondet_uint() & 1] = 42;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  int byte = ((unsigned char *)cells)[sizeof(unsigned) - 1];
  pthread_join(t, 0);
  return byte;
}
