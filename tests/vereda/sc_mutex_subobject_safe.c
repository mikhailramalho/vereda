// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Native replay selects slot one and completes the worker first.
#include <pthread.h>
#include "../concurrency_native.h"

struct slot {
  int count;
  pthread_mutex_t lock;
} slots[2];
pthread_mutex_t gates[2];

static void *worker(void *arg) {
  pthread_mutex_lock(&slots[1].lock);
  ++slots[1].count;
  pthread_mutex_unlock(&slots[1].lock);
  return 0;
}

int main(void) {
  for (int i = 0; i < 2; ++i) {
    pthread_mutex_init(&slots[i].lock, 0);
    pthread_mutex_init(&gates[i], 0);
  }
  int i = __VERIFIER_nondet_int() & 1;
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_mutex_lock(&gates[i]);
  pthread_mutex_lock(&slots[i].lock);
  ++slots[i].count;
  pthread_mutex_unlock(&slots[i].lock);
  pthread_mutex_unlock(&gates[i]);
  pthread_join(t, 0);
  if (slots[1].count != 1 + i) reach_error();
}
