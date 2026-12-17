// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
#include <pthread.h>
#include <stdlib.h>

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
void *root;

void *clear(void *arg) {
  pthread_mutex_lock(&lock);
  root = 0;
  pthread_mutex_unlock(&lock);
  return 0;
}

void *worker(void *arg) {
  pthread_mutex_lock(&lock);
  root = malloc(8);
  pthread_mutex_unlock(&lock);
  return 0;
}

int main(void) {
  pthread_t thread, other;
  pthread_create(&other, 0, clear, 0);
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
  pthread_join(other, 0);
}
