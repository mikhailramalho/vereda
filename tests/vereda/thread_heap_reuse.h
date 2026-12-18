#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>

extern void reach_error(void);
static uintptr_t saved;

static void *worker(void *arg) {
  void *p = malloc(16);
  saved = (uintptr_t)p;
  free(p);
  return 0;
}

static void release_worker_block(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
