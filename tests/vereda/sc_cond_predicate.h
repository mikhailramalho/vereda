#include "sc_posix_review.h"

static pthread_mutex_t lock;
static pthread_cond_t changed;
static int ready, pending, payload;

static void *publish(void *arg) {
  pthread_mutex_lock(&lock);
  payload = 42;
  ready = 1;
  pending = 0;
  pthread_cond_broadcast(&changed);
  pthread_mutex_unlock(&lock);
  return 0;
}

int main(void) {
  pthread_t worker;
  pthread_mutex_init(&lock, 0);
  pthread_cond_init(&changed, 0);
  pending = 1;
  pthread_mutex_lock(&lock);
  pthread_create(&worker, 0, publish, 0);
  while (!ready || pending)
    pthread_cond_wait(&changed, &lock);
  A(ready && !pending && payload == EXPECTED);
  pthread_mutex_unlock(&lock);
  pthread_join(worker, 0);
}
