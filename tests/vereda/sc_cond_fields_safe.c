// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

struct state {
  pthread_cond_t first;
  int value;
  pthread_cond_t second;
} global;

static void *worker(void *arg) {
  struct state *local = arg;
  local->value = global.value + 1;
  pthread_cond_signal(&global.first);
  pthread_cond_broadcast(&local->second);
  return 0;
}

int main(void) {
  struct state local;
  pthread_cond_init(&global.first, 0);
  pthread_cond_init(&local.second, 0);
  global.value = 5;
  pthread_t t;
  pthread_create(&t, 0, worker, &local);
  pthread_join(t, 0);
  if (local.value != 6) reach_error();
}
