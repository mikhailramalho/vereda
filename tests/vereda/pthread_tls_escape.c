// RUN: --property-file %S/properties/no-data-race.prp
// RUN: --property-file %S/properties/unreach-call.prp
// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION UNKNOWN:.*escaping thread-local storage
#include <pthread.h>

static _Thread_local int data;
static int *published;

static void *worker(void *arg) {
  published = &data;
  return 0;
}

int main(void) {
  pthread_t worker_id;
  pthread_create(&worker_id, 0, worker, 0);
  pthread_join(worker_id, 0);
}
