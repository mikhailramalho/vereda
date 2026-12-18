// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>

static int shared;
static _Thread_local int *slot;

static void *worker(void *arg) {
  slot = &shared;
  ++*slot;
  return 0;
}

int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
}
