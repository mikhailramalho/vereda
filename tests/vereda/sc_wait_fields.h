#include "sc_posix_review.h"

#if defined(VEREDA_NATIVE) && defined(WRITE_AFTER_UNLOCK)
// Order the native read before the second write. Vereda sees the race.
static pthread_barrier_t read_done;
#endif

struct Gate {
  int ready;
  int value;
  pthread_cond_t changed;
  pthread_mutex_t lock;
};

static void *publish(void *arg) {
  struct Gate *g = arg;
  pthread_mutex_lock(&g->lock);
  g->value = 42;
  g->ready = 1;
  pthread_cond_signal(&g->changed);
  pthread_mutex_unlock(&g->lock);
#ifdef WRITE_AFTER_UNLOCK
#ifdef VEREDA_NATIVE
  pthread_barrier_wait(&read_done);
#endif
  g->value = 0;
#endif
  return 0;
}

static void await(struct Gate *g) {
  while (!g->ready)
    pthread_cond_wait(&g->changed, &g->lock);
  A(g->value == EXPECTED);
}

int main(void) {
  struct Gate g;
  pthread_t worker;
  g.ready = g.value = 0;
  pthread_mutex_init(&g.lock, 0);
  pthread_cond_init(&g.changed, 0);
  pthread_mutex_lock(&g.lock);
#if defined(VEREDA_NATIVE) && defined(WRITE_AFTER_UNLOCK)
  pthread_barrier_init(&read_done, 0, 2);
#endif
  pthread_create(&worker, 0, publish, &g);
  await(&g);
  pthread_mutex_unlock(&g.lock);
#if defined(VEREDA_NATIVE) && defined(WRITE_AFTER_UNLOCK)
  pthread_barrier_wait(&read_done);
#endif
  pthread_join(worker, 0);
#if defined(VEREDA_NATIVE) && defined(WRITE_AFTER_UNLOCK)
  pthread_barrier_destroy(&read_done);
#endif
}
