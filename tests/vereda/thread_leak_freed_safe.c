// RUN: --memory-leak-check --force-malloc-success
// RUN: -m32 --memory-leak-check --force-malloc-success
// EXPECT-NOT: ^VERIFICATION FAILED$
// The worker frees its block. Only valid-memsafety's leak check reads the
// threaded free ledger, so this check must not report the block lost.
#include <pthread.h>
#include <stdlib.h>

void *worker(void *arg) {
  int *q = malloc(sizeof *q);
  if (q) *q = 1;
  free(q);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
