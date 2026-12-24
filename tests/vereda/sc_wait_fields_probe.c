// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: mutex probe may observe repeated lock reacquisition$
#include <pthread.h>

struct gate {
  int ready;
  pthread_cond_t changed;
  pthread_mutex_t lock;
};

static void *waiter(void *arg) {
  struct gate *g = arg;
  pthread_mutex_lock(&g->lock);
  while (!g->ready)
    pthread_cond_wait(&g->changed, &g->lock);
  pthread_mutex_unlock(&g->lock);
  return 0;
}

int main(void) {
  struct gate g;
  pthread_t worker;
  g.ready = 0;
  pthread_mutex_init(&g.lock, 0);
  pthread_cond_init(&g.changed, 0);
  pthread_create(&worker, 0, waiter, &g);
  if (!pthread_mutex_trylock(&g.lock))
    pthread_mutex_unlock(&g.lock);
  pthread_mutex_lock(&g.lock);
  g.ready = 1;
  pthread_cond_signal(&g.changed);
  pthread_mutex_unlock(&g.lock);
  pthread_join(worker, 0);
}
