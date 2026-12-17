// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>

void *root;

void *worker(void *arg) {
  return malloc(8);
}

int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  void *p;
  pthread_join(thread, &p);
  root = p;
}
