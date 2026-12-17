// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>

void *worker(void *arg) {
  free(arg);
  return 0;
}

int main(void) {
  pthread_t thread;
  int *p = malloc(sizeof *p);
  if (!p) return 0;
  pthread_create(&thread, 0, worker, p);
  pthread_join(thread, 0);
}
