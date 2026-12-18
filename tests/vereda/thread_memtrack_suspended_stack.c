// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>

// While the worker waits in the helper, its caller holds the only copy.
pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;
static void wait_for_gate(void) {
  pthread_mutex_lock(&gate);
  pthread_mutex_unlock(&gate);
}

static void *worker(void *arg) {
  void *volatile saved = malloc(8);
  wait_for_gate();
  free(saved);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_mutex_lock(&gate);
  pthread_create(&t, 0, worker, 0);
  return 0;
}
