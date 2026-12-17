// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
#include <pthread.h>
#include <stdlib.h>

void **root;

void *worker(void *arg) {
  root = malloc(sizeof *root);
  if (root) {
    void **p = malloc(sizeof *p);
    *root = p;
    if (p) *p = root;
  }
  return 0;
}

int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
  if (root) *root = 0;
}
