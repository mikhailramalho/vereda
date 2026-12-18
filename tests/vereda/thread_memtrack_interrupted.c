// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION UNKNOWN: threaded memtrack requires suspended roots$
#include <pthread.h>
#include <stdlib.h>

void *worker(void *arg) {
  void *p = malloc(8);
  free(p);
  return 0;
}

int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  return 0;
}
