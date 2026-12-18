// RUN: --memory-leak-check --force-malloc-success
// RUN: -m32 --memory-leak-check --force-malloc-success
// EXPECT: ^VERIFICATION FAILED$
// The worker keeps its block past the end of the program.
#include <pthread.h>
#include <stdlib.h>

void *worker(void *arg) {
  int *q = malloc(sizeof *q);
  if (q) *q = 1;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
