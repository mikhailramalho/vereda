// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"

struct item { int value; pthread_cond_t cond; };
struct args { struct item *chosen; };
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

static void *worker(void *arg) {
  struct item *item = ((struct args *)arg)->chosen;
  struct timespec deadline = {0, 0};
  pthread_mutex_lock(&mutex);
  int r = pthread_cond_timedwait(&item->cond, &mutex, &deadline);
  if (r != 0 && r != ETIMEDOUT) reach_error();
  item->value = 42;
  pthread_cond_broadcast(&item->cond);
  pthread_mutex_unlock(&mutex);
  return 0;
}

int main(void) {
  struct item a, b;
  pthread_cond_init(&a.cond, 0);
  pthread_cond_init(&b.cond, 0);
  struct args args;
  args.chosen = __VERIFIER_nondet_int() ? &a : &b;
  pthread_t thread;
  pthread_create(&thread, 0, worker, &args);
  pthread_join(thread, 0);
  if (args.chosen->value != 42) reach_error();
  pthread_cond_destroy(&a.cond);
  pthread_cond_destroy(&b.cond);
}
