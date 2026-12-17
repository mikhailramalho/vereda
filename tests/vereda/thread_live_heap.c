// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION UNKNOWN: threaded memtrack requires shared heap reachability$
#include <pthread.h>
#include <stdlib.h>

void *p;

void *worker(void *arg) {
  p = malloc(8);
  return 0;
}

int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
}
