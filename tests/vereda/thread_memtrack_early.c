// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>

void *root;

void *worker(void *arg) {
  exit(0);
}

int main(void) {
  pthread_t thread;
  root = malloc(8);
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
  root = 0;
}
