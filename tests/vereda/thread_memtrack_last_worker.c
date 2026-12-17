// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
#include <pthread.h>
#include <stdlib.h>

void *worker(void *arg) {
  void *p = malloc(8);
  pthread_exit(p);
}

int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  pthread_exit(0);
}
