// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --ub-data-race-check --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --ub-data-race-check --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Distinct global pointer slots publish two separate heap locks.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"

static pthread_mutex_t *a, *b;

static void *allocate(size_t n) {
  void *p = malloc(n);
  if (!p) abort();
  return p;
}

static void *worker(void *arg) {
  pthread_mutex_lock(a);
  pthread_mutex_lock(b);
  pthread_mutex_unlock(b);
  pthread_mutex_unlock(a);
  return 0;
}

int main(void) {
  pthread_t t;
  a = allocate(sizeof *a);
  b = allocate(sizeof *b);
  pthread_mutex_init(a, 0);
  pthread_mutex_init(b, 0);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
#ifdef VEREDA_NATIVE
  pthread_mutex_destroy(a);
  pthread_mutex_destroy(b);
  free(a);
  free(b);
#endif
  return 0;
}
