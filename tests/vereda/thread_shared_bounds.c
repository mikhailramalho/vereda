// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
#include <pthread.h>

int values[2], pos = 2;

void *worker(void *arg) {
  values[pos] = 1;
  return 0;
}

int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
}
