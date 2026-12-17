// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION UNKNOWN: threaded memtrack requires intact pointers$
#include <pthread.h>
#include <stdlib.h>

void *root;

void *worker(void *arg) {
  root = malloc(8);
  return 0;
}

int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
  ((unsigned char *)&root)[1] = 0;
}
